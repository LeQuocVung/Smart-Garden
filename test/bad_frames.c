/* Gui cac frame sai chuan toi mot thiet bi dang chay (Kich ban 4 trong docs/demo/demo.md).
 * Cach dung: ./bad_frames [IP] [PORT], mac dinh 127.0.0.1 41002 */
#include "framing.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

static int connect_to(const char *ip, int port)
{
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    if (port < 1 || port > 65535 || inet_pton(AF_INET, ip, &address.sin_addr) != 1) {
        fprintf(stderr, "Dia chi khong hop le: %s:%d\n", ip, port);
        return -1;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0 || framing_set_io_timeout(fd, 3) != FRAME_OK ||
        connect(fd, (const struct sockaddr *)&address, sizeof address) != 0) {
        perror("Khong ket noi duoc thiet bi");
        if (fd >= 0) {
            close(fd);
        }
        return -1;
    }
    return fd;
}

static void show_reply(const char *title, int fd)
{
    char reply[MAX_PAYLOAD_SIZE + 1];
    int result = recv_frame(fd, reply, sizeof reply);
    const char *text = reply;
    if (result == FRAME_ERR_TIMEOUT) {
        text = "<khong tra loi>";
    } else if (result != FRAME_OK) {
        text = "<server dong ket noi>";
    }
    printf("%s: %s\n", title, text);
    close(fd);
}

static int send_text(const char *title, const char *ip, int port, const char *payload)
{
    int fd = connect_to(ip, port);
    if (fd < 0) {
        return -1;
    }
    if (send_frame(fd, payload) != FRAME_OK) {
        perror("Khong gui duoc frame");
        close(fd);
        return -1;
    }
    show_reply(title, fd);
    return 0;
}

int main(int argc, char **argv)
{
    const char *ip = argc > 1 ? argv[1] : "127.0.0.1";
    int port = argc > 2 ? atoi(argv[2]) : 41002;

    if (send_text("1. Gui lenh truoc HELLO", ip, port, "GET_INFO|2|FAKE_TOKEN") != 0 ||
        send_text("2. Sai protocol version", ip, port, "HELLO|99|APP-TEST|123456") != 0) {
        return EXIT_FAILURE;
    }
    int fd = connect_to(ip, port);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    uint32_t length = htonl(999999);
    if (send(fd, &length, sizeof length, MSG_NOSIGNAL) != (ssize_t)sizeof length) {
        perror("Khong gui duoc frame");
        close(fd);
        return EXIT_FAILURE;
    }
    show_reply("3. Frame vuot qua 4096 bytes", fd);
    return EXIT_SUCCESS;
}
