CC = gcc
CFLAGS = -Wall -Wextra -pthread -Iinclude

# Liệt kê các file .c của Người 3
SRCS = src/common/logger.c \
       src/device_logic/device_logic.c \
       src/device_logic/sensor.c \
       src/device_logic/irrigation.c \
       src/device_logic/fertilizer.c \
       src/device_logic/light.c \
       src/device_logic/device_config.c \
       src/device_logic/device_state.c \
       src/device_logic/logic_clock.c

OBJS = $(SRCS:.c=.o)

# Rule mặc định (chỉ để báo)
all:
	@echo "Dùng lệnh 'make test_app' để build file test."

# Rule build file test_app
test_app: $(OBJS) src/test_main.c
	$(CC) $(CFLAGS) $(OBJS) src/test_main.c -o test_app

# Rule biên dịch từng file .c thành .o (Lưu ý: Phải dùng phím TAB để thụt lề)
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Rule dọn dẹp
clean:
	rm -f src/common/*.o src/device_logic/*.o test_app