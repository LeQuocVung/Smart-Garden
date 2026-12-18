/* Black-box tests for an already built garden_client.
 *
 * From the repository root, run make test_client. Set GARDEN_CLIENT if the binary lives
 * elsewhere, or pass test names to run only those. The fake devices use ephemeral TCP ports
 * and UDP 127.0.0.1:37020, so stop any demo using that port first. Each case runs in its own
 * process and temporary directory. The keepalive case takes over a minute. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_DEVICES 4
#define MAX_COMMANDS 256
#define TEXT 256
#define TEST_LIMIT_SEC 150

#define CHECK(condition)                     \
    do {                                     \
        if (!(condition)) {                  \
            fail(__LINE__, #condition);      \
        }                                    \
    } while (0)

static char binary[PATH_MAX];

static void fail(int line, const char *what)
{
    fprintf(stderr, "  test_controller.c:%d: %s\n", line, what);
    FILE *log = fopen("terminal0.log", "r");
    if (log) {
        char text[512];
        while (fgets(text, sizeof text, log)) {
            fprintf(stderr, "    | %s", text);
        }
    }
    _exit(1);
}

static double now_sec(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void pause_ms(long ms)
{
    struct timespec delay = {ms / 1000, ms % 1000 * 1000000};
    nanosleep(&delay, NULL);
}

#define WAIT_FOR_SEC(condition, limit)               \
    do {                                             \
        double until = now_sec() + (limit);          \
        while (!(condition) && now_sec() < until) {  \
            pause_ms(50);                            \
        }                                            \
        CHECK(condition);                            \
    } while (0)
#define WAIT_FOR(condition) WAIT_FOR_SEC(condition, 12)

/* ------------------------------------------------------------ fake devices */

typedef struct {
    char id[32], kind[16], auth_id[32], password[64], token[80];
    char sample_id[32];
    int sample_age, port, listener;
    /* Irrigation / fertilizer: running total reported in INFO (empty = not reported) */
    char run_id[24], total[32];
    /* Behaviour switches */
    int reject_once, drop_ack, silent, alter_id, oversized_reply, hold_info;
    /* What the device saw. Guarded by lock, like everything the sessions touch. */
    char app_ids[8][64];
    int logins;
    struct {
        char op[24], key[64], value[TEXT];
    } commands[MAX_COMMANDS];
    int command_count;
    char deliveries[MAX_COMMANDS][TEXT];
    int delivery_count;
    int info_pending, inspect_socket, pipelined;
    char error[TEXT];
} Device;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Device devices[MAX_DEVICES];
static int device_count;

typedef struct {
    Device *device;
    int fd;
} Session;

static int seen(const int *counter)
{
    pthread_mutex_lock(&lock);
    int value = *counter;
    pthread_mutex_unlock(&lock);
    return value;
}

static void set(int *field, int value)
{
    pthread_mutex_lock(&lock);
    *field = value;
    pthread_mutex_unlock(&lock);
}

static int read_exact(int fd, void *buffer, size_t length)
{
    char *next = buffer;
    while (length > 0) {
        ssize_t n = recv(fd, next, length, 0);
        if (n <= 0) {
            return -1;
        }
        next += n;
        length -= (size_t)n;
    }
    return 0;
}

static void send_split(int fd, const char *payload)
{
    char frame[4100];
    size_t size = strlen(payload);
    uint32_t length = htonl((uint32_t)size);
    memcpy(frame, &length, 4);
    memcpy(frame + 4, payload, size);
    /* Split inside the header so the client must reassemble frames. */
    if (send(fd, frame, 2, MSG_NOSIGNAL) == 2) {
        (void)!send(fd, frame + 2, size + 2, MSG_NOSIGNAL);
    }
}

/* Returns capacity + 1 when there are too many fields. */
static int split(char *text, char separator, char **fields, int capacity)
{
    int count = 0;
    while (text && count < capacity) {
        fields[count++] = text;
        text = strchr(text, separator);
        if (text) {
            *text++ = '\0';
        }
    }
    return text ? capacity + 1 : count;
}

/* Record a broken expectation on the device side; finish() reports it. */
#define EXPECT(condition)                                                           \
    do {                                                                            \
        if (!(condition)) {                                                         \
            snprintf(dev->error, sizeof dev->error, "%s: %s", dev->id, #condition); \
            return 0;                                                               \
        }                                                                           \
    } while (0)

/* Store a sample as source,sample_id,values and check its age. */
static int record_sample(Device *dev, char *value)
{
    char *part[8];
    int count = split(value, ',', part, 8);
    EXPECT(count == (strcmp(dev->kind, "IRRIGATION") ? 6 : 4));
    EXPECT(atoi(part[2]) >= 5 && atoi(part[2]) < 660);
    char *out = dev->deliveries[dev->delivery_count++];
    int used = snprintf(out, TEXT, "%s,%s", part[0], part[1]);
    for (int i = 3; i < count; ++i) {
        used += snprintf(out + used, TEXT - (size_t)used, ",%s", part[i]);
    }
    return 1;
}

static int answer_hello(Device *dev, char **field, int count, unsigned *next_id, char *reply,
                        size_t size)
{
    EXPECT(count == 4 && !strcmp(field[0], "HELLO") && !strcmp(field[1], "1"));
    EXPECT(strlen(field[2]) > 0 && strlen(field[2]) <= 31 && dev->logins < 8);
    strcpy(dev->app_ids[dev->logins++], field[2]);
    if (strcmp(field[3], dev->password)) {
        snprintf(reply, size, "AUTH_FAIL|1|INVALID_CREDENTIALS");
    } else {
        snprintf(reply, size, "AUTH_OK|1|%s|%s|%s|Demo", dev->auth_id, dev->token, dev->kind);
        *next_id = 2;
    }
    return 1;
}

/* Wait with the reply pending and see whether the client sends another request meanwhile. */
static int watch_for_overlap(Device *dev, int fd)
{
    dev->hold_info = 0;
    dev->info_pending = 1;
    for (int i = 0; i < 100 && !dev->inspect_socket; ++i) {
        pthread_mutex_unlock(&lock);
        pause_ms(50);
        pthread_mutex_lock(&lock);
    }
    EXPECT(dev->inspect_socket);
    pthread_mutex_unlock(&lock);
    struct pollfd event = {.fd = fd, .events = POLLIN};
    int ready = poll(&event, 1, 350);
    pthread_mutex_lock(&lock);
    dev->pipelined = ready != 0;
    return 1;
}

static void format_info(const Device *dev, char *info, size_t size)
{
    if (!strcmp(dev->kind, "IRRIGATION")) {
        snprintf(info, size, "POWER=ON;HMIN=30;HMAX=70");
        if (dev->run_id[0]) {
            snprintf(info + strlen(info), size - strlen(info), ";RUN_ID=%s;WATERED_TOTAL_SEC=%s",
                     dev->run_id, dev->total);
        }
    } else if (!strcmp(dev->kind, "FERTILIZER")) {
        snprintf(info, size, "CONCENTRATION_G_PER_L=2.5;VOLUME_L=5;FERTILIZER_MASS_G=12.5");
        if (dev->run_id[0]) {
            snprintf(info + strlen(info), size - strlen(info), ";RUN_ID=%s;FERTILIZED_TOTAL_G=%s",
                     dev->run_id, dev->total);
        }
    } else {
        snprintf(info, size,
                 "POWER=ON;SENSOR_DATA_VALID=YES;HUMIDITY=32;N=1;P=2;K=3;SAMPLE_INTERVAL_MIN=5;"
                 "LAST_UPDATE=123;SAMPLE_ID=%s;SAMPLE_AGE_SEC=%d",
                 dev->sample_id, dev->sample_age);
    }
}

/* Build the reply to one request. Returns 0 to drop the connection. Called with lock held. */
static int answer(Device *dev, int fd, char *payload, unsigned *next_id, char *reply, size_t size)
{
    char *field[8];
    int count = split(payload, '|', field, 8);
    reply[0] = '\0';
    if (*next_id == 1) {
        return answer_hello(dev, field, count, next_id, reply, size);
    }
    EXPECT(count >= 3 && strtoul(field[1], NULL, 10) == *next_id && !strcmp(field[2], dev->token));
    EXPECT(dev->command_count < MAX_COMMANDS);
    unsigned id = (*next_id)++ + (dev->alter_id ? 1 : 0);
    const char *op = field[0];
    int password = !strcmp(op, "CHANGE_PASSWORD");
    snprintf(dev->commands[dev->command_count].op, 24, "%s", op);
    if (count == 5 && !password) {
        snprintf(dev->commands[dev->command_count].key, 64, "%s", field[3]);
        snprintf(dev->commands[dev->command_count].value, TEXT, "%s", field[4]);
    }
    ++dev->command_count;

    if (dev->silent) {
        return 1;
    }
    if (dev->oversized_reply) {
        uint32_t length = htonl(4097);
        (void)!send(fd, &length, sizeof length, MSG_NOSIGNAL);
        return 0;
    }
    if (!strcmp(op, "GET_INFO")) {
        if (dev->hold_info && !watch_for_overlap(dev, fd)) {
            return 0;
        }
        char info[TEXT];
        format_info(dev, info, sizeof info);
        snprintf(reply, size, "INFO|%u|%s|%s|%s", id, dev->id, dev->kind, info);
    } else if (!strcmp(op, "SET_PARAM") && count == 5 && !strcmp(field[3], "SENSOR_SAMPLE")) {
        if (!record_sample(dev, field[4])) {
            return 0;
        }
        if (dev->drop_ack) {
            dev->drop_ack = 0;
            return 0;
        }
        snprintf(reply, size,
                 dev->reject_once ? "ERROR|%u|INVALID_ARGUMENT|Rejected" : "OK|%u|SAMPLE_ACCEPTED",
                 id);
        dev->reject_once = 0;
    } else if (password) {
        EXPECT(count == 5 && !strcmp(field[3], dev->password));
        snprintf(dev->password, sizeof dev->password, "%s", field[4]);
        snprintf(reply, size, "OK|%u|PASSWORD_CHANGED", id);
    } else {
        snprintf(reply, size, "OK|%u|DONE", id);
    }
    return 1;
}

static void *serve_session(void *argument)
{
    Session session = *(Session *)argument;
    free(argument);
    unsigned next_id = 1;
    for (;;) {
        uint32_t length;
        char payload[4097], reply[1024];
        if (read_exact(session.fd, &length, sizeof length) != 0) {
            break;
        }
        length = ntohl(length);
        if (length == 0 || length > 4096) {
            pthread_mutex_lock(&lock);
            snprintf(session.device->error, TEXT, "bad frame length %u", length);
            pthread_mutex_unlock(&lock);
            break;
        }
        if (read_exact(session.fd, payload, length) != 0) {
            break;
        }
        payload[length] = '\0';
        pthread_mutex_lock(&lock);
        int keep = answer(session.device, session.fd, payload, &next_id, reply, sizeof reply);
        pthread_mutex_unlock(&lock);
        if (!keep) {
            break;
        }
        if (reply[0]) {
            send_split(session.fd, reply);
        }
        if (next_id == 1 || strstr(reply, "|PASSWORD_CHANGED")) {
            break;
        }
    }
    close(session.fd);
    return NULL;
}

static void *serve_device(void *argument)
{
    Device *dev = argument;
    int fd;
    while ((fd = accept4(dev->listener, NULL, NULL, SOCK_CLOEXEC)) >= 0) {
        Session *session = malloc(sizeof *session);
        pthread_t thread;
        if (!session) {
            abort();
        }
        *session = (Session){dev, fd};
        if (pthread_create(&thread, NULL, serve_session, session) != 0) {
            abort();
        }
        pthread_detach(thread);
    }
    return NULL;
}

static int bind_local(int type, int port, int *bound)
{
    int fd = socket(AF_INET, type | SOCK_CLOEXEC, 0);
    struct sockaddr_in address = {.sin_family = AF_INET,
                                  .sin_port = htons((uint16_t)port),
                                  .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    CHECK(fd >= 0 && bind(fd, (struct sockaddr *)&address, sizeof address) == 0);
    CHECK(getsockname(fd, (struct sockaddr *)&address, &size) == 0);
    if (bound) {
        *bound = ntohs(address.sin_port);
    }
    return fd;
}

static Device *add_device(const char *id, const char *kind)
{
    Device *dev = &devices[device_count++];
    strcpy(dev->id, id);
    strcpy(dev->auth_id, id);
    strcpy(dev->kind, kind);
    strcpy(dev->password, "demo");
    memset(dev->token, 'a', 64);
    strcpy(dev->sample_id, "deadbeef.1");
    dev->sample_age = 5;
    dev->listener = bind_local(SOCK_STREAM, 0, &dev->port);
    pthread_t thread;
    CHECK(listen(dev->listener, 8) == 0);
    CHECK(pthread_create(&thread, NULL, serve_device, dev) == 0);
    return dev;
}

/* ------------------------------------------------------------ the client under test */

typedef struct {
    pid_t pid;
    int input;
    char log[32];
} Client;

static Client clients[2];
static Client *client = &clients[0];

static void write_file(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(data, 1, size, file) == size && fclose(file) == 0);
}

/* Save the way another controller does: a new file renamed over the old one. */
static void replace_gardens(const char *rows)
{
    write_file("other.dat", rows, strlen(rows));
    CHECK(rename("other.dat", "data/gardens.dat") == 0);
}

/* The result stays valid for the next three calls. */
static char *read_file(const char *path)
{
    static char buffers[4][1 << 18];
    static int next;
    char *buffer = buffers[next++ % 4];
    FILE *file = fopen(path, "rb");
    size_t size = file ? fread(buffer, 1, sizeof buffers[0] - 1, file) : 0;
    buffer[size] = '\0';
    if (file) {
        fclose(file);
    }
    return buffer;
}

static int count_text(const char *text, const char *part)
{
    int count = 0;
    while ((text = strstr(text, part)) != NULL) {
        ++count;
        text += strlen(part);
    }
    return count;
}

static void append_device(char *rows, size_t size, const Device *dev)
{
    size_t used = strlen(rows);
    snprintf(rows + used, size - used, "DEVICE|%s|%s|Demo|127.0.0.1|%d\n", dev->id, dev->kind,
             dev->port);
}

static void launch(int index)
{
    int pipes[2];
    client = &clients[index];
    snprintf(client->log, sizeof client->log, "terminal%d.log", index);
    CHECK(pipe2(pipes, O_CLOEXEC) == 0);
    client->pid = fork();
    CHECK(client->pid >= 0);
    if (client->pid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        signal(SIGPIPE, SIG_DFL);
        int log = open(client->log, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        dup2(pipes[0], STDIN_FILENO);
        dup2(log, STDOUT_FILENO);
        dup2(log, STDERR_FILENO);
        close(log);
        setenv("GARDEN_BROADCAST", "127.0.0.1", 1);
        execl(binary, binary, (char *)NULL);
        _exit(127);
    }
    close(pipes[0]);
    client->input = pipes[1];
}

static void enter_lines(const char *first, ...)
{
    va_list lines;
    va_start(lines, first);
    for (const char *line = first; line; line = va_arg(lines, const char *)) {
        CHECK(dprintf(client->input, "%s\n", line) > 0);
    }
    va_end(lines);
}
#define enter(...) enter_lines(__VA_ARGS__, (char *)NULL)

/* One garden holding every device, then select it. */
static void start(void)
{
    char rows[1024] = "GARDEN|G001|Demo\n";
    for (int i = 0; i < device_count; ++i) {
        append_device(rows, sizeof rows, &devices[i]);
    }
    strcat(rows, "END\n");
    write_file("data/gardens.dat", rows, strlen(rows));
    launch(0);
    enter("2", "1");
}

static void login_with(int index, const char *password)
{
    char number[12];
    snprintf(number, sizeof number, "%d", index);
    enter("5", number, "1", password);
}

static void login(int index) { login_with(index, "demo"); }

static int exit_status(void)
{
    int status = -1;
    double until = now_sec() + 12;
    while (waitpid(client->pid, &status, WNOHANG) == 0) {
        CHECK(now_sec() < until);
        pause_ms(20);
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static const char *finish(void)
{
    enter("0");
    close(client->input);
    CHECK(exit_status() == 0);
    pthread_mutex_lock(&lock);
    for (int i = 0; i < device_count; ++i) {
        if (devices[i].error[0]) {
            fail(__LINE__, devices[i].error);
        }
    }
    pthread_mutex_unlock(&lock);
    return read_file(client->log);
}

static int shows(const char *text) { return strstr(read_file(client->log), text) != NULL; }

static void check_ops(const Device *dev, const char *expected)
{
    char actual[1024] = "";
    for (int i = 0; i < dev->command_count; ++i) {
        size_t used = strlen(actual);
        snprintf(actual + used, sizeof actual - used, "%s%s", i ? " " : "", dev->commands[i].op);
    }
    if (strcmp(actual, expected)) {
        fprintf(stderr, "  got: %s\n", actual);
        fail(__LINE__, expected);
    }
}

static int count_ops(Device *dev, const char *op)
{
    pthread_mutex_lock(&lock);
    int count = 0;
    for (int i = 0; i < dev->command_count; ++i) {
        count += !strcmp(dev->commands[i].op, op);
    }
    pthread_mutex_unlock(&lock);
    return count;
}

static int has_command(Device *dev, const char *key, const char *value)
{
    pthread_mutex_lock(&lock);
    int found = 0;
    for (int i = 0; i < dev->command_count; ++i) {
        found |= !strcmp(dev->commands[i].key, key) && !strcmp(dev->commands[i].value, value);
    }
    pthread_mutex_unlock(&lock);
    return found;
}

/* ------------------------------------------------------------ session and protocol */

static void test_auth_commands_password_and_relogin(void)
{
    Device *dev = add_device("L1", "LIGHT");
    start();
    login_with(1, "wrong");
    enter("1", "demo", "2", "3", "4", "7", "1", "5", "1", "35");
    /* A wrong current password is refused before the new one is asked for. */
    enter("6", "nope", "6", "demo", "changed", "other");
    enter("6", "demo", "changed", "changed", "1", "demo", "1", "changed", "2", "0");
    const char *output = finish();
    CHECK(count_text(output, "Login rejected") == 2);
    CHECK(count_text(output, "Wrong current password.") == 1);
    CHECK(count_text(output, "New password: ") == 2);
    CHECK(strstr(output, "Confirmation differs from the new password."));
    CHECK(strstr(output, "PASSWORD_CHANGED"));
    CHECK(!strstr(output, dev->token));
    check_ops(dev, "GET_INFO CONTROL CONTROL MANUAL SET_PARAM CHANGE_PASSWORD GET_INFO");
    CHECK(!strcmp(dev->commands[1].value, "ON") && !strcmp(dev->commands[2].value, "OFF"));
    CHECK(!strcmp(dev->commands[3].key, "LIGHT_ON"));
}

static void test_stopped_device_is_not_a_wrong_password(void)
{
    Device *dev = add_device("L1", "LIGHT");
    start();
    shutdown(dev->listener, SHUT_RDWR);
    close(dev->listener);
    login(1);
    enter("0");
    const char *output = finish();
    CHECK(strstr(output, "Cannot connect. Check that the device is running"));
    CHECK(!strstr(output, "Login rejected"));
}

static void test_oversized_auth_token(void)
{
    Device *dev = add_device("L1", "LIGHT");
    memset(dev->token, 'a', 65);
    start();
    login(1);
    enter("0");
    CHECK(strstr(finish(), "Invalid protocol response"));
    CHECK(dev->command_count == 0);
}

static void test_oversized_frame_is_protocol_error(void)
{
    add_device("L1", "LIGHT")->oversized_reply = 1;
    start();
    login(1);
    enter("2", "0");
    const char *output = finish();
    CHECK(strstr(output, "Invalid protocol response"));
    CHECK(!strstr(output, "Request timed out"));
}

static void test_wrong_identity(void)
{
    Device *dev = add_device("L1", "LIGHT");
    strcpy(dev->auth_id, "OTHER");
    start();
    login(1);
    enter("0");
    CHECK(strstr(finish(), "Invalid protocol response"));
    CHECK(dev->command_count == 0);
}

static void test_wrong_request_id(void)
{
    add_device("L1", "LIGHT")->alter_id = 1;
    start();
    login(1);
    enter("2", "0");
    CHECK(strstr(finish(), "Invalid protocol response"));
}

static void test_unanswered_request_times_out(void)
{
    add_device("L1", "LIGHT")->silent = 1;
    start();
    login(1);
    double began = now_sec();
    enter("2", "0");
    CHECK(strstr(finish(), "Request timed out"));
    CHECK(now_sec() - began > 4.5 && now_sec() - began < 9);
}

static void test_keepalive_and_cli_share_session(void)
{
    Device *dev = add_device("L1", "LIGHT");
    start();
    login(1);
    WAIT_FOR_SEC(seen(&dev->command_count) >= 1, 25);
    pause_ms(42000);
    CHECK(seen(&dev->command_count) >= 3);
    for (int i = 0; i < 30; ++i) {
        enter("2");
    }
    WAIT_FOR(seen(&dev->command_count) >= 31);
    enter("2", "0");
    finish();
    CHECK(dev->command_count >= 34);
}

static void test_cli_waits_for_background_sensor_response(void)
{
    Device *dev = add_device("S1", "SENSOR");
    dev->hold_info = 1;
    start();
    login(1);
    WAIT_FOR_SEC(seen(&dev->info_pending), 9);
    enter("2");
    set(&dev->inspect_socket, 1);
    WAIT_FOR(seen(&dev->command_count) >= 2);
    enter("0");
    finish();
    CHECK(!dev->pipelined);
}

/* ------------------------------------------------------------ device menu */

static void test_device_menu_numbers(void)
{
    Device *dev = add_device("F1", "FERTILIZER");
    start();
    /* Offline only 1 (log in) and 0 (back) exist. */
    enter("5", "1", "2", "3", "7", "1", "demo");
    enter("2", "3", "4", "8", "1", "0");
    const char *output = finish();
    CHECK(strstr(output, "1. Disconnect  2. Info  3. Power on  4. Power off"));
    CHECK(strstr(output, "7. Manual control"));
    CHECK(count_text(output, "Invalid choice.") == 4);
    check_ops(dev, "GET_INFO CONTROL CONTROL");
    CHECK(!strcmp(dev->commands[1].value, "ON") && !strcmp(dev->commands[2].value, "OFF"));
    CHECK(strstr(read_file("data/gardens.dat"), "DEVICE|F1|"));
}

static void test_manual_menu_of_each_type(void)
{
    Device *feed = add_device("F1", "FERTILIZER");
    Device *pump = add_device("I1", "IRRIGATION");
    Device *soil = add_device("S1", "SENSOR");
    soil->sample_age = 660; /* Keep the relay quiet. */
    start();
    login(1);
    enter("7", "0", "7", "2", "7", "1", "0");
    login(2);
    enter("7", "1", "7", "2", "0");
    login(3);
    enter("7", "0");
    const char *output = finish();
    /* Choice 2 does not exist on the feeder, and 7 does not exist on a sensor. */
    CHECK(count_text(output, "Invalid choice.") == 2);
    check_ops(feed, "MANUAL");
    CHECK(!strcmp(feed->commands[0].key, "FERTILIZE"));
    check_ops(pump, "MANUAL MANUAL");
    CHECK(!strcmp(pump->commands[0].key, "PUMP_ON") && !strcmp(pump->commands[1].key, "PUMP_OFF"));
}

static void test_fertilizer_units(void)
{
    add_device("F1", "FERTILIZER");
    start();
    login(1);
    enter("2", "0");
    const char *output = finish();
    CHECK(strstr(output, "2.5 g/L") && strstr(output, "5 L") && strstr(output, "12.5 g"));
}

static void test_individual_humidity_thresholds(void)
{
    Device *dev = add_device("I1", "IRRIGATION");
    start();
    login(1);
    enter("5", "9", "5", "1", "70", "5", "2", "30", "5", "1", "40", "5", "2", "80", "0");
    finish();
    char updates[1024] = "";
    for (int i = 0; i < dev->command_count; ++i) {
        if (!strcmp(dev->commands[i].op, "SET_PARAM")) {
            size_t used = strlen(updates);
            snprintf(updates + used, sizeof updates - used, "%s=%s;", dev->commands[i].key,
                     dev->commands[i].value);
        }
    }
    CHECK(!strcmp(updates, "HMIN=40;HMAX=80;"));
    CHECK(count_text(read_file(client->log), "Invalid choice.") == 1);
}

/* ------------------------------------------------------------ sensor relay */

static void test_lost_ack_reconnect(void)
{
    add_device("S1", "SENSOR");
    Device *pump = add_device("I1", "IRRIGATION");
    pump->drop_ack = 1;
    start();
    login(1);
    enter("0");
    login(2);
    enter("0");
    WAIT_FOR(seen(&pump->delivery_count) == 1);
    login(2);
    enter("0");
    WAIT_FOR(seen(&pump->delivery_count) >= 2);
    pause_ms(5500);
    finish();
    CHECK(pump->delivery_count == 2);
    CHECK(!strcmp(pump->deliveries[0], "S1,deadbeef.1,32"));
    CHECK(!strcmp(pump->deliveries[1], "S1,deadbeef.1,32"));
}

static void test_reconnect_after_ack_waits_for_new_sample_id(void)
{
    Device *sensor = add_device("S1", "SENSOR");
    Device *pump = add_device("I1", "IRRIGATION");
    start();
    login(1);
    enter("0");
    login(2);
    WAIT_FOR(seen(&pump->delivery_count) == 1);
    enter("1", "1", "demo");
    WAIT_FOR(seen(&pump->logins) == 2);
    int polls = seen(&sensor->command_count);
    WAIT_FOR(seen(&sensor->command_count) >= polls + 2);
    CHECK(seen(&pump->delivery_count) == 1);
    pthread_mutex_lock(&lock);
    strcpy(sensor->sample_id, "deadbeef.2");
    pthread_mutex_unlock(&lock);
    WAIT_FOR(seen(&pump->delivery_count) == 2);
    enter("0");
    finish();
    CHECK(!strcmp(pump->deliveries[0], "S1,deadbeef.1,32"));
    CHECK(!strcmp(pump->deliveries[1], "S1,deadbeef.2,32"));
}

static void test_two_gardens_retry_complete_sample_and_skip_expired_sample(void)
{
    Device *sensor_a = add_device("SA", "SENSOR");
    Device *pump = add_device("IA", "IRRIGATION");
    Device *sensor_b = add_device("SB", "SENSOR");
    Device *feed = add_device("FB", "FERTILIZER");
    sensor_a->sample_age = 660;
    feed->reject_once = 1;
    char rows[1024] = "GARDEN|G001|Garden 1\n";
    append_device(rows, sizeof rows, sensor_a);
    append_device(rows, sizeof rows, pump);
    strcat(rows, "END\nGARDEN|G002|Garden 2\n");
    append_device(rows, sizeof rows, sensor_b);
    append_device(rows, sizeof rows, feed);
    strcat(rows, "END\n");
    write_file("data/gardens.dat", rows, strlen(rows));
    launch(0);
    for (int garden = 1; garden <= 2; ++garden) {
        enter("2", garden == 1 ? "1" : "2");
        login(1);
        enter("0");
        login(2);
        enter("0");
    }
    WAIT_FOR(seen(&feed->delivery_count) >= 2);
    CHECK(seen(&sensor_a->command_count) >= 1);
    CHECK(seen(&pump->delivery_count) == 0);
    set(&sensor_a->sample_age, 5);
    WAIT_FOR(seen(&pump->delivery_count) == 1);
    finish();
    CHECK(pump->delivery_count == 1 && !strcmp(pump->deliveries[0], "SA,deadbeef.1,32"));
    CHECK(feed->delivery_count == 2);
    CHECK(!strcmp(feed->deliveries[0], "SB,deadbeef.1,1,2,3"));
    CHECK(!strcmp(feed->deliveries[1], "SB,deadbeef.1,1,2,3"));
}

/* The sensor hears once about each new amount of water and fertilizer used. */
static void test_water_and_fertilizer_reach_the_sensor(void)
{
    Device *sensor = add_device("S1", "SENSOR");
    Device *pump = add_device("I1", "IRRIGATION");
    Device *feed = add_device("F1", "FERTILIZER");
    strcpy(pump->run_id, "00aa");
    strcpy(pump->total, "0");
    strcpy(feed->run_id, "00bb");
    strcpy(feed->total, "12.5");
    start();
    login(1);
    enter("0");
    login(2);
    enter("0");
    login(3);
    enter("0");
    WAIT_FOR(count_ops(sensor, "SET_PARAM") >= 1);
    pause_ms(5500);
    CHECK(count_ops(sensor, "SET_PARAM") == 1); /* nothing watered yet, 12.5 g sent once */
    pthread_mutex_lock(&lock);
    strcpy(pump->total, "10");
    strcpy(feed->total, "25");
    pthread_mutex_unlock(&lock);
    WAIT_FOR(count_ops(sensor, "SET_PARAM") >= 3);
    pause_ms(5500);
    finish();
    CHECK(count_ops(sensor, "SET_PARAM") == 3);
    CHECK(has_command(sensor, "FERTILIZER_APPLIED", "F1,00bb,12.5"));
    CHECK(has_command(sensor, "WATER_APPLIED", "I1,00aa,10"));
    CHECK(has_command(sensor, "FERTILIZER_APPLIED", "F1,00bb,25"));
}

/* ------------------------------------------------------------ App ID */

static void test_app_id_first_run_and_restart(void)
{
    char first[64] = "";
    CHECK(unlink("data/app_id.conf") == 0);
    for (int run = 0; run < 2; ++run) {
        launch(0);
        const char *output = finish();
        char actual[64];
        snprintf(actual, sizeof actual, "%s", read_file("data/app_id.conf"));
        actual[strcspn(actual, "\r\n")] = '\0';
        CHECK(strlen(actual) == 30 && !strncmp(actual, "APP-", 4));
        CHECK(strspn(actual + 4, "0123456789ABCDEF") == 26);
        CHECK(strstr(output, actual));
        CHECK(run == 0 || !strcmp(actual, first));
        strcpy(first, actual);
    }
}

static void test_damaged_app_id_preserved(void)
{
    static const char damaged[] = "bad\0identity";
    char after[64];
    write_file("data/app_id.conf", damaged, sizeof damaged - 1);
    launch(0);
    close(client->input);
    CHECK(exit_status() != 0);
    FILE *file = fopen("data/app_id.conf", "rb");
    CHECK(file && fread(after, 1, sizeof after, file) == sizeof damaged - 1);
    fclose(file);
    CHECK(!memcmp(after, damaged, sizeof damaged - 1));
}

static void test_legacy_app_id_fits_protocol_without_rewriting_file(void)
{
    static const char legacy[] = "APP-0123456789abcdef0123456789abcdef\r\n";
    Device *dev = add_device("L1", "LIGHT");
    write_file("data/app_id.conf", legacy, strlen(legacy));
    start();
    login(1);
    enter("2", "0");
    finish();
    CHECK(dev->logins == 1 && strlen(dev->app_ids[0]) == 31);
    CHECK(!strncmp(dev->app_ids[0], legacy, 31));
    CHECK(!strcmp(read_file("data/app_id.conf"), legacy));
}

/* ------------------------------------------------------------ gardens on disk */

static void test_failed_save_keeps_current_garden(void)
{
    start();
    WAIT_FOR(shows("Garden: Demo"));
    CHECK(rename("data/gardens.dat", "original.dat") == 0 && mkdir("data/gardens.dat", 0700) == 0);
    enter("6", "CannotSave");
    const char *output = finish();
    CHECK(strstr(output, "Garden update:"));
    CHECK(!strstr(output, "Garden: CannotSave"));
    CHECK(count_text(output, "Garden: Demo") >= 2);
}

static void test_damaged_garden_and_overlong_cli_input(void)
{
    static const char rows[] = "GARDEN|G001|Bad\nDEVICE|invalid\nEND\nGARDEN|G002|Good\nEND\n";
    char nines[401];
    memset(nines, '9', 400);
    nines[400] = '\0';
    write_file("data/gardens.dat", rows, strlen(rows));
    launch(0);
    enter(nines, "2", "1", "6", "Renamed");
    const char *output = finish();
    CHECK(strstr(output, "Skipped 1 damaged") && strstr(output, "Invalid choice"));
    CHECK(!strcmp(read_file("data/gardens.dat"), "GARDEN|G002|Renamed\nEND\n"));
}

static void test_second_controller_sees_saved_changes(void)
{
    static const char empty[] = "GARDEN|G001|Demo\nEND\n";
    Device *dev = add_device("L1", "LIGHT");
    write_file("data/gardens.dat", empty, strlen(empty));
    launch(0);
    enter("2", "1");
    WAIT_FOR(shows("Garden: Demo (0 device(s))"));

    /* Another controller renames the garden; this one must not save over that. */
    launch(1);
    enter("2", "1", "6", "Shared");
    WAIT_FOR(shows("Garden: Shared"));
    client = &clients[0];
    enter("6", "Second");
    WAIT_FOR(shows("Garden: Second"));
    CHECK(shows("Garden list changed by another controller, reloaded."));

    /* A device added elsewhere is usable at once and survives a save from here. */
    char rows[512] = "GARDEN|G001|Second\n";
    append_device(rows, sizeof rows, dev);
    strcat(rows, "END\n");
    replace_gardens(rows);
    login(1);
    enter("2", "0", "1", "Third");
    const char *output = finish();
    CHECK(strstr(output, "Garden: Second (1 device(s))"));
    CHECK(dev->logins == 1 && dev->command_count == 1);
    strcat(rows, "GARDEN|G002|Third\nEND\n");
    CHECK(!strcmp(read_file("data/gardens.dat"), rows));
    client = &clients[1];
    finish();
}

static void test_change_made_during_an_edit_is_not_overwritten(void)
{
    static const char other[] = "GARDEN|G001|Other\nEND\n";
    start();
    WAIT_FOR(shows("Garden: Demo"));
    enter("6");
    WAIT_FOR(shows("Garden name: "));
    replace_gardens(other);
    enter("Mine");
    const char *output = finish();
    CHECK(strstr(output, "another controller just changed the list"));
    CHECK(!strcmp(read_file("data/gardens.dat"), other));
}

/* ------------------------------------------------------------ discovery */

static int open_responder(void) { return bind_local(SOCK_DGRAM, 37020, NULL); }

/* Answer one DISCOVER with the given datagrams. The list ends with NULL. */
static void respond(int udp, const char *const *replies)
{
    struct pollfd event = {.fd = udp, .events = POLLIN};
    struct sockaddr_in from;
    socklen_t size = sizeof from;
    char packet[128];
    CHECK(poll(&event, 1, 6000) == 1);
    ssize_t n = recvfrom(udp, packet, sizeof packet - 1, 0, (struct sockaddr *)&from, &size);
    CHECK(n > 0);
    packet[n] = '\0';
    CHECK(!strcmp(packet, "DISCOVER|1|APP-11223344"));
    for (; *replies; ++replies) {
        CHECK(sendto(udp, *replies, strlen(*replies), 0, (struct sockaddr *)&from, size) > 0);
    }
}

static void check_empty_scan(void)
{
    start();
    double began = now_sec();
    enter("3");
    CHECK(strstr(finish(), "0 device(s) found."));
    CHECK(now_sec() - began > 2.5 && now_sec() - began < 7);
}

static void test_udp_no_response(void)
{
    open_responder();
    check_empty_scan();
}

static void test_udp_unused_port(void) { check_empty_scan(); }

static void test_udp_discovery(void)
{
    static const char *const replies[] = {
        "DEVICE|1|bad|LIGHT|70000|Demo", "DEVICE|1|L1|LIGHT|41004|Lamp",
        "DEVICE|1|L1|LIGHT|41004|Lamp", "DEVICE|1|S1|SENSOR|41001|Soil", NULL};
    int udp = open_responder();
    start();
    enter("3");
    respond(udp, replies);
    const char *output = finish();
    CHECK(strstr(output, "2 device(s) found."));
    CHECK(strstr(output, "L1  LIGHT  127.0.0.1:41004"));
    CHECK(strstr(output, "S1  SENSOR  127.0.0.1:41001"));
}

static void test_add_scans_first_and_explains_refusals(void)
{
    static const char *const replies[] = {"DEVICE|1|S1|SENSOR|41001|Soil",
                                          "DEVICE|1|S2|SENSOR|41005|Soil", NULL};
    int udp = open_responder();
    start();
    /* Nothing was scanned yet, so 4 has to scan by itself. */
    enter("4");
    respond(udp, replies);
    enter("99", "4", "-1", "4", "1", "4", "1", "4", "2", "2", "7");
    const char *output = finish();
    CHECK(count_text(output, "Invalid choice. Enter 1-2, or 0 to go back.") == 2);
    CHECK(strstr(output, "Invalid choice. Enter 1-1, or 0 to go back."));
    CHECK(count_text(output, "Garden saved.") == 1);
    CHECK(strstr(output, "Garden: Demo (1 device(s))"));
    CHECK(strstr(output, "S1 is already in garden Demo."));
    CHECK(strstr(output, "This garden already has a sensor."));
}

static void test_scan_follows_device_to_new_address(void)
{
    int udp = open_responder();
    Device *dev = add_device("L1", "LIGHT");
    char reply[128], saved[64];
    snprintf(reply, sizeof reply, "DEVICE|1|L1|LIGHT|%d|Demo", dev->port);
    snprintf(saved, sizeof saved, "|127.0.0.1|%d\n", dev->port);
    const char *const replies[] = {reply, NULL};
    dev->port = 1; /* The saved address is stale. */
    start();
    enter("3");
    respond(udp, replies);
    login(1);
    enter("2", "0");
    const char *output = finish();
    CHECK(strstr(output, "L1 is now at 127.0.0.1:"));
    CHECK(dev->command_count == 1);
    CHECK(strstr(read_file("data/gardens.dat"), saved));
}

/* ------------------------------------------------------------ runner */

#define CASE(name) {#name, test_##name}
static const struct {
    const char *name;
    void (*run)(void);
} cases[] = {
    CASE(auth_commands_password_and_relogin),
    CASE(stopped_device_is_not_a_wrong_password),
    CASE(oversized_auth_token),
    CASE(oversized_frame_is_protocol_error),
    CASE(wrong_identity),
    CASE(wrong_request_id),
    CASE(unanswered_request_times_out),
    CASE(cli_waits_for_background_sensor_response),
    CASE(device_menu_numbers),
    CASE(manual_menu_of_each_type),
    CASE(fertilizer_units),
    CASE(individual_humidity_thresholds),
    CASE(lost_ack_reconnect),
    CASE(reconnect_after_ack_waits_for_new_sample_id),
    CASE(two_gardens_retry_complete_sample_and_skip_expired_sample),
    CASE(water_and_fertilizer_reach_the_sensor),
    CASE(app_id_first_run_and_restart),
    CASE(damaged_app_id_preserved),
    CASE(legacy_app_id_fits_protocol_without_rewriting_file),
    CASE(failed_save_keeps_current_garden),
    CASE(damaged_garden_and_overlong_cli_input),
    CASE(second_controller_sees_saved_changes),
    CASE(change_made_during_an_edit_is_not_overwritten),
    CASE(udp_no_response),
    CASE(udp_unused_port),
    CASE(udp_discovery),
    CASE(add_scans_first_and_explains_refusals),
    CASE(scan_follows_device_to_new_address),
    CASE(keepalive_and_cli_share_session),
};

static int remove_entry(const char *path, const struct stat *info, int type, struct FTW *walk)
{
    (void)info;
    (void)type;
    (void)walk;
    return remove(path);
}

static int run_case(size_t index)
{
    char root[] = "/tmp/garden-test-XXXXXX";
    if (!mkdtemp(root)) {
        perror("mkdtemp");
        return 0;
    }
    pid_t pid = fork();
    if (pid == 0) {
        if (chdir(root) != 0 || mkdir("data", 0700) != 0) {
            _exit(1);
        }
        alarm(TEST_LIMIT_SEC);
        write_file("data/app_id.conf", "APP-11223344\n", 13);
        cases[index].run();
        _exit(0);
    }
    int status = -1;
    if (pid > 0) {
        waitpid(pid, &status, 0);
    }
    nftw(root, remove_entry, 8, FTW_DEPTH | FTW_PHYS);
    return pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(int argc, char **argv)
{
    const char *path = getenv("GARDEN_CLIENT");
    if (!realpath(path ? path : "./garden_client", binary)) {
        perror("garden_client");
        return EXIT_FAILURE;
    }
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, NULL, _IONBF, 0);
    int total = 0, passed = 0;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        int wanted = argc == 1;
        for (int j = 1; j < argc; ++j) {
            wanted |= !strcmp(argv[j], cases[i].name);
        }
        if (!wanted) {
            continue;
        }
        int ok = run_case(i);
        printf("%-4s %s\n", ok ? "ok" : "FAIL", cases[i].name);
        ++total;
        passed += ok;
    }
    printf("%d/%d test controller dat\n", passed, total);
    return total > 0 && passed == total ? EXIT_SUCCESS : EXIT_FAILURE;
}
