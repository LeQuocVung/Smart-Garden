CC = gcc
CFLAGS = -Wall -Wextra -pthread -Iinclude
LDLIBS = -lm

LOGIC_SRCS = src/common/logger.c \
       src/device_logic/device_logic.c \
       src/device_logic/sensor.c \
       src/device_logic/irrigation.c \
       src/device_logic/fertilizer.c \
       src/device_logic/light.c \
       src/device_logic/device_config.c \
       src/device_logic/device_state.c \
       src/device_logic/logic_clock.c \
       src/device_logic/param_parse.c \
       src/device_logic/sensor_snapshot.c \
       src/device_logic/settings_store.c \
       src/device_logic/manual_controller.c \
       src/device_logic/automatic_controller.c

PROTOCOL_SRCS = src/common/framing.c src/common/parser.c
CLIENT_SRCS = $(wildcard src/client/*.c) $(PROTOCOL_SRCS) src/device_logic/sensor_snapshot.c
SERVER_SRCS = src/device_simulator_main.c $(wildcard src/device_server/*.c) $(PROTOCOL_SRCS) $(LOGIC_SRCS)
CLIENT_OBJS = $(CLIENT_SRCS:.c=.o)
SERVER_OBJS = $(SERVER_SRCS:.c=.o)
DEMO_OBJS = src/test_main.o $(LOGIC_SRCS:.c=.o)
OBJS = $(sort $(CLIENT_OBJS) $(SERVER_OBJS) $(DEMO_OBJS))
HEADERS = $(wildcard include/*.h)

.PHONY: all test test_client clean
all: garden_client device_simulator

garden_client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@ $(LDLIBS)

device_simulator: $(SERVER_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@ $(LDLIBS)

test_app: $(DEMO_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Rule biên dịch từng file .c thành .o (Lưu ý: Phải dùng phím TAB để thụt lề)
%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OBJS): $(HEADERS)

# Rule dọn dẹp
clean:
	rm -f $(OBJS) garden_client device_simulator test_app test_logic test_controller bad_frames
# Test tu dong cho Device Logic: dung dong ho gia thay cho logic_clock.c
TEST_LOGIC_SRCS = $(filter-out src/device_logic/logic_clock.c,$(LOGIC_SRCS)) \
                  test/fake_clock.c test/test_device_logic.c

test_logic: $(TEST_LOGIC_SRCS) $(HEADERS) test/fake_clock.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -Itest $(TEST_LOGIC_SRCS) -o $@ $(LDLIBS)

test: test_logic
	./test_logic

# Test garden_client voi cac thiet bi gia lap (hay dung demo dang chay truoc)
test_controller: test/test_controller.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< -o $@

test_client: garden_client test_controller
	./test_controller

# Cong cu gui frame sai chuan cho Kich ban 4 trong docs/demo/demo.md
bad_frames: test/bad_frames.c src/common/framing.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) test/bad_frames.c src/common/framing.c -o $@
