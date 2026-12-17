"""Black-box tests for an already built garden_client.

From the repository root, run python3 test/test_controller.py -v. Set GARDEN_CLIENT
if the binary lives elsewhere. The test peers use ephemeral TCP ports and UDP
127.0.0.1:37020. Stop any local discovery responder on that port before running.
Each case gets a temporary data directory. The keepalive case takes over a minute.
"""
import os
import select
import socket
import socketserver
import struct
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path

BINARY = Path(os.environ.get("GARDEN_CLIENT", "./garden_client")).resolve()


def read_exact(stream, length):
    data = bytearray()
    while len(data) < length:
        part = stream.recv(length - len(data))
        if not part:
            raise EOFError
        data.extend(part)
    return data


class Device(socketserver.ThreadingTCPServer):
    daemon_threads = True

    def __init__(self, device_id, kind):
        super().__init__(("127.0.0.1", 0), Session)
        self.device_id, self.kind = device_id, kind
        self.password = "demo"
        self.auth_id = device_id
        self.token = "a" * 64
        self.app_ids = []
        self.commands = []
        self.errors = []
        self.sample_id = "deadbeef.1"
        self.sample_age = 5
        self.reject_once = None
        self.deliveries = []
        self.drop_ack = False
        self.silent = False
        self.alter_id = False
        self.oversized_reply = False
        self.hold_info = False
        self.info_pending = threading.Event()
        self.inspect_socket = threading.Event()
        self.pipelined = False
        self.thread = threading.Thread(target=self.serve_forever, daemon=True)
        self.thread.start()

    def close(self):
        self.shutdown()
        self.server_close()
        self.thread.join()


class Session(socketserver.BaseRequestHandler):
    def handle(self):
        dev = self.server
        self.request.settimeout(60)
        next_id = 2
        authenticated = False
        try:
            while True:
                length, = struct.unpack("!I", read_exact(self.request, 4))
                assert 0 < length <= 4096
                fields = read_exact(self.request, length).decode("ascii").split("|")
                op = fields[0]
                if not authenticated:
                    assert fields[:2] == ["HELLO", "1"] and len(fields) == 4
                    assert 0 < len(fields[2]) <= 31
                    dev.app_ids.append(fields[2])
                    authenticated = fields[-1] == dev.password
                    answer = (f"AUTH_OK|1|{dev.auth_id}|{dev.token}|{dev.kind}|Demo"
                              if authenticated else "AUTH_FAIL|1|INVALID_CREDENTIALS")
                else:
                    assert fields[1:3] == [str(next_id), dev.token], fields[:2]
                    rid = next_id + int(dev.alter_id)
                    next_id += 1
                    dev.commands.append((op, tuple(fields[3:]) if op != "CHANGE_PASSWORD" else ()))
                    if dev.silent:
                        continue
                    if dev.oversized_reply:
                        self.request.sendall(struct.pack("!I", 4097))
                        return
                    if op == "GET_INFO":
                        if dev.hold_info:
                            dev.hold_info = False
                            dev.info_pending.set()
                            if not dev.inspect_socket.wait(5):
                                raise AssertionError("CLI did not reach overlap test")
                            dev.pipelined = bool(select.select([self.request], [], [], .35)[0])
                        info = (f"POWER=ON;SENSOR_DATA_VALID=YES;HUMIDITY=32;N=1;P=2;K=3;"
                                f"SAMPLE_INTERVAL_MIN=5;LAST_UPDATE=123;SAMPLE_ID={dev.sample_id};"
                                f"SAMPLE_AGE_SEC={dev.sample_age}")
                        if dev.kind == "IRRIGATION":
                            info = "POWER=ON;HMIN=30;HMAX=70"
                        if dev.kind == "FERTILIZER":
                            info = "CONCENTRATION_G_PER_L=2.5;VOLUME_L=5;FERTILIZER_MASS_G=12.5"
                        answer = f"INFO|{rid}|{dev.device_id}|{dev.kind}|{info}"
                    elif op == "SET_PARAM" and fields[3] == "SENSOR_SAMPLE":
                        source, sample_id, age, *values = fields[4].split(",")
                        assert 5 <= int(age) < 660, age
                        assert len(values) == (1 if dev.kind == "IRRIGATION" else 3), values
                        dev.deliveries.append((source, sample_id, *values))
                        if dev.drop_ack:
                            dev.drop_ack = False
                            return
                        if fields[3] == dev.reject_once:
                            dev.reject_once = None
                            answer = f"ERROR|{rid}|INVALID_ARGUMENT|Rejected"
                        else:
                            answer = f"OK|{rid}|SAMPLE_ACCEPTED"
                    elif op == "CHANGE_PASSWORD":
                        assert fields[3] == dev.password
                        dev.password = fields[4]
                        answer = f"OK|{rid}|PASSWORD_CHANGED"
                    else:
                        answer = f"OK|{rid}|DONE"
                payload = answer.encode("ascii")
                frame = struct.pack("!I", len(payload)) + payload
                self.request.sendall(frame[:2])
                self.request.sendall(frame[2:])
                if not authenticated or op == "CHANGE_PASSWORD":
                    return
        except (EOFError, ConnectionError, TimeoutError):
            pass
        except Exception as exc:
            dev.errors.append(repr(exc))


class ClientTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        (self.root / "data").mkdir()
        (self.root / "data/app_id.conf").write_text("APP-11223344\n")
        self.devices = []

    def device(self, ident, kind):
        device = Device(ident, kind)
        self.devices.append(device)
        self.addCleanup(device.close)
        return device

    def start(self, garden_data=None, select_first=True):
        rows = ["GARDEN|G001|Demo"]
        for dev in self.devices:
            rows.append(f"DEVICE|{dev.device_id}|{dev.kind}|Demo|127.0.0.1|{dev.server_address[1]}")
        (self.root / "data/gardens.dat").write_text(
            "\n".join(rows + ["END", ""]) if garden_data is None else garden_data)
        self.output_file = (self.root / "terminal.log").open("wb")
        self.addCleanup(self.output_file.close)
        self.proc = subprocess.Popen([str(BINARY)], cwd=self.root, stdin=subprocess.PIPE,
                                     stdout=self.output_file, stderr=subprocess.STDOUT,
                                     env=dict(os.environ, GARDEN_BROADCAST="127.0.0.1"))
        def cleanup():
            if self.proc.poll() is None:
                self.proc.kill()
            self.proc.communicate()
        self.addCleanup(cleanup)
        if select_first:
            self.enter("2", "1")

    def enter(self, *lines):
        self.proc.stdin.write(("\n".join(lines) + "\n").encode())
        self.proc.stdin.flush()

    def login(self, index, password="demo"):
        self.enter("5", str(index), "1", password)

    def finish(self):
        self.enter("0")
        self.proc.communicate(timeout=12)
        output = (self.root / "terminal.log").read_bytes()
        self.assertEqual(self.proc.returncode, 0, output)
        for dev in self.devices:
            self.assertFalse(dev.errors, dev.errors)
        return output.decode()

    def wait_for(self, condition, timeout=12):
        until = time.monotonic() + timeout
        while not condition() and time.monotonic() < until:
            time.sleep(.05)
        self.assertTrue(condition())

    def test_auth_commands_password_and_relogin(self):
        dev = self.device("L1", "LIGHT")
        self.start()
        self.login(1, "wrong")
        self.enter("1", "demo", "2", "3", "4", "7", "1", "5", "1", "35",
                   "6", "demo", "changed", "changed", "1", "demo", "1", "changed", "2", "0")
        output = self.finish()
        self.assertEqual(output.count("Login rejected"), 2)
        self.assertIn("PASSWORD_CHANGED", output)
        self.assertNotIn(dev.token, output)
        self.assertEqual([op for op, _ in dev.commands],
                         ["GET_INFO","CONTROL","CONTROL","MANUAL","SET_PARAM","CHANGE_PASSWORD","GET_INFO"])

    def test_app_id_first_run_and_restart(self):
        identity = self.root / "data/app_id.conf"
        identity.unlink()
        for launch in range(2):
            run = subprocess.run([str(BINARY)], cwd=self.root, input=b"0\n",
                                 capture_output=True, timeout=5)
            self.assertEqual(run.returncode, 0, run.stderr)
            actual = identity.read_text().strip()
            self.assertRegex(actual, r"^APP-[A-F0-9]{26}$")
            self.assertIn(actual.encode(), run.stdout)
            if launch == 0:
                first = actual
            else:
                self.assertEqual(actual, first)

    def test_damaged_app_id_preserved(self):
        identity = self.root / "data/app_id.conf"
        identity.write_bytes(b"bad\x00identity")
        run = subprocess.run([str(BINARY)], cwd=self.root, input=b"0\n",
                             capture_output=True, timeout=5)
        self.assertNotEqual(run.returncode, 0)
        self.assertEqual(identity.read_bytes(), b"bad\x00identity")

    def test_legacy_app_id_fits_protocol_without_rewriting_file(self):
        dev = self.device("L1", "LIGHT")
        identity = self.root / "data/app_id.conf"
        old_value = "APP-" + "0123456789abcdef" * 2
        identity.write_bytes((old_value + "\r\n").encode())
        self.start()
        self.login(1)
        self.enter("2", "0")
        self.finish()
        self.assertEqual(dev.app_ids, [old_value[:31]])
        self.assertEqual(identity.read_bytes(), (old_value + "\r\n").encode())

    def test_oversized_auth_token(self):
        dev = self.device("L1", "LIGHT")
        dev.token = "a" * 65
        self.start()
        self.login(1)
        self.enter("0")
        self.assertIn("Invalid protocol response", self.finish())
        self.assertEqual(dev.commands, [])

    def test_oversized_frame_is_protocol_error(self):
        dev = self.device("L1", "LIGHT")
        dev.oversized_reply = True
        self.start()
        self.login(1)
        self.enter("2", "0")
        output = self.finish()
        self.assertIn("Invalid protocol response", output)
        self.assertNotIn("Request timed out", output)

    def test_failed_save_keeps_current_garden(self):
        self.start()
        self.wait_for(lambda: b"Garden: Demo" in (self.root / "terminal.log").read_bytes())
        target = self.root / "data/gardens.dat"
        target.rename(self.root / "original.dat")
        target.mkdir()
        self.enter("6", "CannotSave")
        output = self.finish()
        self.assertIn("Garden update:", output)
        self.assertNotIn("Garden: CannotSave", output)
        self.assertGreaterEqual(output.count("Garden: Demo"), 2)

    def check_empty_scan(self):
        self.start()
        start = time.monotonic()
        self.enter("3")
        self.assertIn("0 device(s) found.", self.finish())
        self.assertGreater(time.monotonic() - start, 2.5)
        self.assertLess(time.monotonic() - start, 7)

    def test_udp_no_response(self):
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.addCleanup(udp.close)
        udp.bind(("127.0.0.1", 37020))
        self.check_empty_scan()

    def test_udp_unused_port(self):
        self.check_empty_scan()

    def test_wrong_identity(self):
        dev = self.device("L1", "LIGHT")
        dev.auth_id = "OTHER"
        self.start()
        self.login(1)
        self.enter("0")
        self.assertIn("Invalid protocol response", self.finish())
        self.assertEqual(dev.commands, [])

    def test_wrong_request_id(self):
        dev = self.device("L1", "LIGHT")
        dev.alter_id = True
        self.start()
        self.login(1)
        self.enter("2", "0")
        self.assertIn("Invalid protocol response", self.finish())

    def test_unanswered_request_times_out(self):
        dev = self.device("L1", "LIGHT")
        dev.silent = True
        self.start()
        self.login(1)
        start = time.monotonic()
        self.enter("2","0")
        self.assertIn("Request timed out", self.finish())
        self.assertGreater(time.monotonic()-start, 4.5)
        self.assertLess(time.monotonic()-start, 9)

    def test_lost_ack_reconnect(self):
        self.device("S1","SENSOR")
        dest = self.device("I1","IRRIGATION")
        dest.drop_ack = True
        self.start()
        self.login(1)
        self.enter("0")
        self.login(2)
        self.enter("0")
        self.wait_for(lambda: len(dest.deliveries) == 1)
        self.login(2)
        self.enter("0")
        self.wait_for(lambda: len(dest.deliveries) >= 2)
        time.sleep(5.5)
        self.finish()
        self.assertEqual(dest.deliveries, [("S1", "deadbeef.1", "32")] * 2)

    def test_reconnect_after_ack_waits_for_new_sample_id(self):
        sensor = self.device("S1", "SENSOR")
        pump = self.device("I1", "IRRIGATION")
        self.start()
        self.login(1)
        self.enter("0")
        self.login(2)
        self.wait_for(lambda: len(pump.deliveries) == 1)
        self.enter("1", "1", "demo")
        self.wait_for(lambda: len(pump.app_ids) == 2)
        polls = len(sensor.commands)
        self.wait_for(lambda: len(sensor.commands) >= polls + 2)
        self.assertEqual(pump.deliveries, [("S1", "deadbeef.1", "32")])
        sensor.sample_id = "deadbeef.2"
        self.wait_for(lambda: len(pump.deliveries) == 2)
        self.assertEqual(pump.deliveries[-1], ("S1", "deadbeef.2", "32"))
        self.enter("0")
        self.finish()

    def test_keepalive_and_cli_share_session(self):
        dev = self.device("L1","LIGHT")
        self.start()
        self.login(1)
        self.wait_for(lambda: len(dev.commands) >= 1, 25)
        time.sleep(42)
        self.assertGreaterEqual(len(dev.commands), 3)
        self.enter(*(["2"] * 30))
        self.wait_for(lambda: len(dev.commands) >= 31)
        self.enter("2","0")
        self.finish()
        self.assertGreaterEqual(len(dev.commands), 34)

    def test_two_gardens_retry_complete_sample_and_skip_expired_sample(self):
        sensor_a = self.device("SA", "SENSOR")
        pump = self.device("IA", "IRRIGATION")
        sensor_b = self.device("SB", "SENSOR")
        fertilizer = self.device("FB", "FERTILIZER")
        sensor_a.sample_age = 660
        fertilizer.reject_once = "SENSOR_SAMPLE"
        rows = []
        for index, pair in enumerate(((sensor_a, pump), (sensor_b, fertilizer)), start=1):
            rows.append(f"GARDEN|G00{index}|Garden {index}")
            for dev in pair:
                rows.append(f"DEVICE|{dev.device_id}|{dev.kind}|Demo|127.0.0.1|{dev.server_address[1]}")
            rows.append("END")
        self.start("\n".join(rows) + "\n")
        for garden in (1, 2):
            self.enter("2", str(garden))
            for device in (1, 2):
                self.login(device)
                self.enter("0")
        self.wait_for(lambda: len(fertilizer.deliveries) >= 2)
        self.assertGreaterEqual(len(sensor_a.commands), 1)
        self.assertEqual(pump.deliveries, [])
        sensor_a.sample_age = 5
        self.wait_for(lambda: len(pump.deliveries) == 1)
        self.finish()
        self.assertEqual(pump.deliveries, [("SA", "deadbeef.1", "32")])
        self.assertEqual(fertilizer.deliveries, [("SB", "deadbeef.1", "1", "2", "3")] * 2)

    def test_cli_waits_for_background_sensor_response(self):
        dev = self.device("S1", "SENSOR")
        dev.hold_info = True
        self.start()
        self.login(1)
        self.assertTrue(dev.info_pending.wait(9))
        self.enter("2")
        dev.inspect_socket.set()
        self.wait_for(lambda: len(dev.commands) >= 2)
        self.enter("0")
        self.finish()
        self.assertFalse(dev.pipelined)

    def test_damaged_garden_and_overlong_cli_input(self):
        self.start("GARDEN|G001|Bad\nDEVICE|invalid\nEND\nGARDEN|G002|Good\nEND\n", False)
        self.enter("9" * 400, "2", "1", "6", "Renamed")
        output = self.finish()
        self.assertIn("Skipped 1 damaged", output)
        self.assertIn("Invalid choice", output)
        self.assertEqual((self.root / "data/gardens.dat").read_text(),
                         "GARDEN|G002|Renamed\nEND\n")

    def test_fertilizer_units(self):
        self.device("F1", "FERTILIZER")
        self.start()
        self.login(1)
        self.enter("2", "0")
        output = self.finish()
        for value in ("2.5 g/L", "5 L", "12.5 g"):
            self.assertIn(value, output)

    def test_individual_humidity_thresholds(self):
        dev = self.device("I1", "IRRIGATION")
        self.start()
        self.login(1)
        for choice, value in (("1", "70"), ("2", "30"), ("1", "40"), ("2", "80")):
            self.enter("5", choice, value)
        self.enter("0")
        self.finish()
        updates = [fields for op, fields in dev.commands if op == "SET_PARAM"]
        self.assertEqual(updates, [("HMIN", "40"), ("HMAX", "80")])

    def test_udp_discovery(self):
        udp = socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        self.addCleanup(udp.close)
        udp.bind(("127.0.0.1",37020))
        udp.settimeout(6)
        self.start()
        self.enter("3")
        packet, addr = udp.recvfrom(128)
        self.assertEqual(packet,b"DISCOVER|1|APP-11223344")
        for reply in (b"DEVICE|1|bad|LIGHT|70000|Demo", b"DEVICE|1|L1|LIGHT|41004|Lamp",
                      b"DEVICE|1|L1|LIGHT|41004|Lamp", b"DEVICE|1|S1|SENSOR|41001|Soil"):
            udp.sendto(reply,addr)
        output = self.finish()
        self.assertIn("2 device(s) found.", output)
        self.assertIn("L1  LIGHT  127.0.0.1:41004", output)
        self.assertIn("S1  SENSOR  127.0.0.1:41001", output)

if __name__ == "__main__":
    unittest.main()

