#include "framing.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void test_normal_frame(void) {
    int sv[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    assert(framing_set_io_timeout(sv[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv[1], IO_TIMEOUT_SEC) == FRAME_OK);

    const char *msg = "GET_INFO|2|TOKEN_XYZ";
    assert(send_frame(sv[0], msg) == FRAME_OK);

    char out[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv[1], out, sizeof(out)) == FRAME_OK);
    assert(strcmp(out, msg) == 0);

    close(sv[0]);
    close(sv[1]);
    printf("[PASS] test_normal_frame\n");
}

static void test_partial_send_recv(void) {
    int sv[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    assert(framing_set_io_timeout(sv[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv[1], IO_TIMEOUT_SEC) == FRAME_OK);

    const char *msg = "SET_PARAM|3|TOK123|HMIN|35";
    uint32_t len = (uint32_t)strlen(msg);
    uint32_t net_len = htonl(len);

    const uint8_t *p_hdr = (const uint8_t *)&net_len;
    for (size_t i = 0; i < sizeof(net_len); i++) {
        assert(send_all(sv[0], p_hdr + i, 1) == FRAME_OK);
    }
    for (size_t i = 0; i < len; i++) {
        assert(send_all(sv[0], msg + i, 1) == FRAME_OK);
    }

    char out[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv[1], out, sizeof(out)) == FRAME_OK);
    assert(strcmp(out, msg) == 0);

    close(sv[0]);
    close(sv[1]);
    printf("[PASS] test_partial_send_recv\n");
}

static void test_peer_close_mid_header_and_mid_frame(void) {
    /* Đóng kết nối ngay khi mới gửi 2/4 byte header */
    int sv1[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv1) == 0);
    assert(framing_set_io_timeout(sv1[1], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(send_all(sv1[0], "\x00\x00", 2) == FRAME_OK);
    close(sv1[0]);

    char out[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv1[1], out, sizeof(out)) == FRAME_EOF);
    close(sv1[1]);

    /* Đóng kết nối khi mới gửi 5/20 byte payload */
    int sv2[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv2) == 0);
    assert(framing_set_io_timeout(sv2[1], IO_TIMEOUT_SEC) == FRAME_OK);
    uint32_t net_len = htonl(20);
    assert(send_all(sv2[0], &net_len, sizeof(net_len)) == FRAME_OK);
    assert(send_all(sv2[0], "HELLO", 5) == FRAME_OK);
    close(sv2[0]);

    assert(recv_frame(sv2[1], out, sizeof(out)) == FRAME_EOF);
    close(sv2[1]);

    printf("[PASS] test_peer_close_mid_header_and_mid_frame\n");
}

static void test_boundary_sizes_and_capacity(void) {
    /* Biên dưới: payload đúng 1 byte */
    int sv_min[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv_min) == 0);
    assert(framing_set_io_timeout(sv_min[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv_min[1], IO_TIMEOUT_SEC) == FRAME_OK);

    assert(send_frame(sv_min[0], "A") == FRAME_OK);
    char tiny_buf[2];
    assert(recv_frame(sv_min[1], tiny_buf, sizeof(tiny_buf)) == FRAME_OK);
    assert(strcmp(tiny_buf, "A") == 0);
    close(sv_min[0]);
    close(sv_min[1]);

    /* Độ dài 0 bị từ chối */
    int sv_zero[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv_zero) == 0);
    assert(framing_set_io_timeout(sv_zero[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv_zero[1], IO_TIMEOUT_SEC) == FRAME_OK);

    uint32_t zero_len = htonl(0);
    assert(send_all(sv_zero[0], &zero_len, sizeof(zero_len)) == FRAME_OK);
    char out[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv_zero[1], out, sizeof(out)) == FRAME_ERR_TOO_LARGE);
    close(sv_zero[0]);
    close(sv_zero[1]);

    /* Chuẩn bị chuỗi payload đúng MAX_PAYLOAD_SIZE byte */
    char max_msg[MAX_PAYLOAD_SIZE + 1];
    memset(max_msg, 'X', MAX_PAYLOAD_SIZE);
    max_msg[MAX_PAYLOAD_SIZE] = '\0';

    /* Buffer nhỏ hơn len + 1 (thiếu chỗ cho '\0') bị từ chối */
    int sv_small[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv_small) == 0);
    assert(framing_set_io_timeout(sv_small[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv_small[1], IO_TIMEOUT_SEC) == FRAME_OK);

    assert(send_frame(sv_small[0], max_msg) == FRAME_OK);
    char small_buf[MAX_PAYLOAD_SIZE];
    assert(recv_frame(sv_small[1], small_buf, sizeof(small_buf)) == FRAME_ERR_TOO_LARGE);
    close(sv_small[0]);
    close(sv_small[1]);

    /* Gửi/nhận frame tối đa MAX_PAYLOAD_SIZE với buffer vừa khít MAX_PAYLOAD_SIZE + 1 */
    int sv_max[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv_max) == 0);
    assert(framing_set_io_timeout(sv_max[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv_max[1], IO_TIMEOUT_SEC) == FRAME_OK);

    assert(send_frame(sv_max[0], max_msg) == FRAME_OK);
    char full_buf[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv_max[1], full_buf, sizeof(full_buf)) == FRAME_OK);
    assert(strcmp(full_buf, max_msg) == 0);
    close(sv_max[0]);
    close(sv_max[1]);

    /* Header vượt MAX_PAYLOAD_SIZE bị từ chối */
    int sv_huge[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv_huge) == 0);
    assert(framing_set_io_timeout(sv_huge[0], IO_TIMEOUT_SEC) == FRAME_OK);
    assert(framing_set_io_timeout(sv_huge[1], IO_TIMEOUT_SEC) == FRAME_OK);

    uint32_t huge_len = htonl(MAX_PAYLOAD_SIZE + 1);
    assert(send_all(sv_huge[0], &huge_len, sizeof(huge_len)) == FRAME_OK);
    assert(recv_frame(sv_huge[1], full_buf, sizeof(full_buf)) == FRAME_ERR_TOO_LARGE);
    close(sv_huge[0]);
    close(sv_huge[1]);

    printf("[PASS] test_boundary_sizes_and_capacity\n");
}

static void test_forbidden_chars_and_invalid_args(void) {
    char buf[64];

    /* Tham số không hợp lệ */
    assert(send_all(-1, "a", 1) == FRAME_ERR_INVALID);
    assert(recv_all(-1, buf, 1) == FRAME_ERR_INVALID);
    assert(send_all(0, NULL, 1) == FRAME_ERR_INVALID);
    assert(recv_all(0, NULL, 1) == FRAME_ERR_INVALID);
    assert(send_frame(-1, "GET_INFO|1|T") == FRAME_ERR_INVALID);
    assert(send_frame(0, NULL) == FRAME_ERR_INVALID);
    assert(recv_frame(-1, buf, sizeof(buf)) == FRAME_ERR_INVALID);
    assert(recv_frame(0, NULL, sizeof(buf)) == FRAME_ERR_INVALID);
    assert(recv_frame(0, buf, 1) == FRAME_ERR_INVALID);
    assert(framing_set_io_timeout(-1, 5) == FRAME_ERR_INVALID);
    assert(framing_set_io_timeout(0, 0) == FRAME_ERR_INVALID);

    /* Ký tự '\n', '\r' trong payload bị từ chối ở send_frame */
    int sv1[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv1) == 0);
    assert(send_frame(sv1[0], "BAD\nMSG") == FRAME_ERR_INVALID);
    assert(send_frame(sv1[0], "BAD\rMSG") == FRAME_ERR_INVALID);
    close(sv1[0]);
    close(sv1[1]);

    /* Byte '\0' nằm giữa payload gửi trực tiếp qua send_all bị recv_frame từ chối */
    int sv2[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv2) == 0);
    assert(framing_set_io_timeout(sv2[1], IO_TIMEOUT_SEC) == FRAME_OK);

    const char raw_nul[] = "ABC\0DEF";
    uint32_t raw_len = htonl(sizeof(raw_nul) - 1);
    assert(send_all(sv2[0], &raw_len, sizeof(raw_len)) == FRAME_OK);
    assert(send_all(sv2[0], raw_nul, sizeof(raw_nul) - 1) == FRAME_OK);
    assert(recv_frame(sv2[1], buf, sizeof(buf)) == FRAME_ERR_INVALID);

    close(sv2[0]);
    close(sv2[1]);
    printf("[PASS] test_forbidden_chars_and_invalid_args\n");
}

static void test_recv_timeout(void) {
    int sv[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    assert(framing_set_io_timeout(sv[1], 1) == FRAME_OK);

    char out[MAX_PAYLOAD_SIZE + 1];
    assert(recv_frame(sv[1], out, sizeof(out)) == FRAME_ERR_TIMEOUT);

    close(sv[0]);
    close(sv[1]);
    printf("[PASS] test_recv_timeout\n");
}

int main(void) {
    test_normal_frame();
    test_partial_send_recv();
    test_peer_close_mid_header_and_mid_frame();
    test_boundary_sizes_and_capacity();
    test_forbidden_chars_and_invalid_args();
    test_recv_timeout();
    printf("All framing boundary and normal tests passed!\n");
    return 0;
}