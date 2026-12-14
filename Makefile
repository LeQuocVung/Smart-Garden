CC = gcc
CFLAGS = -Wall -Wextra -pthread -Iinclude
LDLIBS = -lm

# Liệt kê các file .c của Người 3
SRCS = src/common/logger.c \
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

OBJS = $(SRCS:.c=.o)

# Rule mặc định (chỉ để báo)
all:
	@echo "Dùng lệnh 'make test_app' để build file test."

# Rule build file test_app
test_app: $(OBJS) src/test_main.c
	$(CC) $(CFLAGS) $(OBJS) src/test_main.c -o test_app $(LDLIBS)

# Rule biên dịch từng file .c thành .o (Lưu ý: Phải dùng phím TAB để thụt lề)
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Rule dọn dẹp
clean:
	rm -f src/common/*.o src/device_logic/*.o test_app test_logic
# Test tu dong cho Device Logic: dung dong ho gia thay cho logic_clock.c
TEST_LOGIC_SRCS = $(filter-out src/device_logic/logic_clock.c,$(SRCS)) \
                  test/fake_clock.c test/test_device_logic.c

test_logic: $(TEST_LOGIC_SRCS)
	$(CC) $(CFLAGS) -Itest $(TEST_LOGIC_SRCS) -o test_logic $(LDLIBS)

test: test_logic
	./test_logic
