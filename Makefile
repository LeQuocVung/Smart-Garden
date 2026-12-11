CC = gcc
CFLAGS = -Wall -Wextra -pthread -Iinclude

# Liệt kê các file .c của Người 3
SRCS = src/common/logger.c \
       src/device_logic/device_logic.c \
       src/device_logic/sensor.c \
	   src/device_logic/irrigation.c \
	   src/device_logic/fertilizer.c \
	   src/device_logic/light.c
OBJS = $(SRCS:.c=.o)

# Tạo một file test giả lập để kiểm tra code compile được
test_logic: $(OBJS)
	@echo "Build thành công! Code logic đã sẵn sàng."

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f src/common/*.o src/device_logic/*.o
