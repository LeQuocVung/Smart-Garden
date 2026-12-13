#include "../include/parser.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, msg) do { \
    if (cond) { \
        g_passed++; \
    } else { \
        g_failed++; \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

static void make_buf(char *dst, size_t dst_size, const char *src) {
    assert(strlen(src) + 1 <= dst_size);
    memcpy(dst, src, strlen(src) + 1);
}

/* ================= 1. TEST parser_split ================= */
static void test_split(void) {
    char buf[256];
    char *parts[MAX_PARSER_PARTS];
    int count = -1;
    ProtocolErrorCode rc;

    /* --- Bình thường --- */
    make_buf(buf, sizeof(buf), "GET_INFO|2|TOKEN_XYZ");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 3, "split normal 3 parts");
    CHECK(strcmp(parts[0], "GET_INFO") == 0 &&
          strcmp(parts[1], "2") == 0 &&
          strcmp(parts[2], "TOKEN_XYZ") == 0, "split normal values");

    make_buf(buf, sizeof(buf), "SET_PARAM|10|TOK_I|SENSOR_HUMIDITY|25.5");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 5, "split normal 5 parts");
    CHECK(strcmp(parts[3], "SENSOR_HUMIDITY") == 0 && strcmp(parts[4], "25.5") == 0,
          "split normal set_param values");

    make_buf(buf, sizeof(buf), "SINGLE_TOKEN");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 1 && strcmp(parts[0], "SINGLE_TOKEN") == 0,
          "split single token without pipe");

    /* --- Biên --- */
    CHECK(parser_split(NULL, parts, &count) == ERR_BAD_FORMAT, "split NULL payload");
    buf[0] = '\0';
    CHECK(parser_split(buf, parts, &count) == ERR_BAD_FORMAT, "split empty string");
    make_buf(buf, sizeof(buf), "A|B");
    CHECK(parser_split(buf, NULL, &count) == ERR_BAD_FORMAT, "split NULL parts");
    CHECK(parser_split(buf, parts, NULL) == ERR_BAD_FORMAT, "split NULL count");

    /* Dấu '|' ở đầu, ở cuối, chỉ toàn '|' */
    make_buf(buf, sizeof(buf), "|A|B");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 3 && strcmp(parts[0], "") == 0 &&
          strcmp(parts[1], "A") == 0 && strcmp(parts[2], "B") == 0,
          "split leading pipe");

    make_buf(buf, sizeof(buf), "A|B|");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 3 && strcmp(parts[2], "") == 0,
          "split trailing single pipe");

    make_buf(buf, sizeof(buf), "||");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 3 &&
          strcmp(parts[0], "") == 0 && strcmp(parts[1], "") == 0 && strcmp(parts[2], "") == 0,
          "split only double pipe");

    make_buf(buf, sizeof(buf), "GET_INFO|2|TOK||");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 5 && strcmp(parts[3], "") == 0 && strcmp(parts[4], "") == 0,
          "split trailing double pipe");

    /* "SET_PARAM|2||HMIN|30" có 4 dấu '|' -> 5 phần tử, parts[2] == "" */
    make_buf(buf, sizeof(buf), "SET_PARAM|2||HMIN|30");
    rc = parser_split(buf, parts, &count);
    CHECK(rc == PROTO_OK && count == 5, "split middle double pipe count=5");
    CHECK(strcmp(parts[2], "") == 0 && strcmp(parts[3], "HMIN") == 0,
          "split middle double pipe empty field");

    /* Biên đúng bằng MAX_PARSER_PARTS và vượt MAX_PARSER_PARTS */
    {
        char exact[256];
        char over[256];
        size_t pos_e = 0;
        size_t pos_o = 0;

        for (int i = 0; i < MAX_PARSER_PARTS; i++) {
            if (i > 0) exact[pos_e++] = '|';
            exact[pos_e++] = 'a';
        }
        exact[pos_e] = '\0';
        CHECK(parser_split(exact, parts, &count) == PROTO_OK && count == MAX_PARSER_PARTS,
              "split exact MAX_PARSER_PARTS");

        for (int i = 0; i < MAX_PARSER_PARTS + 1; i++) {
            if (i > 0) over[pos_o++] = '|';
            over[pos_o++] = 'a';
        }
        over[pos_o] = '\0';
        CHECK(parser_split(over, parts, &count) == ERR_BAD_FORMAT,
              "split over MAX_PARSER_PARTS");
    }
}

/* ================= 2. TEST parser_get_cmd ================= */
static void test_get_cmd(void) {
    CommandType cmd = CMD_TYPE_UNKNOWN;

    /* Bình thường */
    CHECK(parser_get_cmd(CMD_HELLO, &cmd) == PROTO_OK && cmd == CMD_TYPE_HELLO, "get_cmd HELLO");
    CHECK(parser_get_cmd(CMD_GET_INFO, &cmd) == PROTO_OK && cmd == CMD_TYPE_GET_INFO, "get_cmd GET_INFO");
    CHECK(parser_get_cmd(CMD_CONTROL, &cmd) == PROTO_OK && cmd == CMD_TYPE_CONTROL, "get_cmd CONTROL");
    CHECK(parser_get_cmd(CMD_SET_PARAM, &cmd) == PROTO_OK && cmd == CMD_TYPE_SET_PARAM, "get_cmd SET_PARAM");
    CHECK(parser_get_cmd(CMD_MANUAL, &cmd) == PROTO_OK && cmd == CMD_TYPE_MANUAL, "get_cmd MANUAL");
    CHECK(parser_get_cmd(CMD_CHANGE_PASSWORD, &cmd) == PROTO_OK && cmd == CMD_TYPE_CHANGE_PASSWORD,
          "get_cmd CHANGE_PASSWORD");

    /* Biên */
    CHECK(parser_get_cmd("", &cmd) == ERR_UNKNOWN_COMMAND && cmd == CMD_TYPE_UNKNOWN,
          "get_cmd empty string");
    CHECK(parser_get_cmd("GET_INFO|2|TOK", &cmd) == ERR_UNKNOWN_COMMAND && cmd == CMD_TYPE_UNKNOWN,
          "get_cmd unsplit payload");
    CHECK(parser_get_cmd("GET_INFO ", &cmd) == ERR_UNKNOWN_COMMAND && cmd == CMD_TYPE_UNKNOWN,
          "get_cmd trailing space");
    CHECK(parser_get_cmd("get_info", &cmd) == ERR_UNKNOWN_COMMAND && cmd == CMD_TYPE_UNKNOWN,
          "get_cmd lowercase");
    CHECK(parser_get_cmd(NULL, &cmd) == ERR_BAD_FORMAT, "get_cmd NULL cmd_str");
    CHECK(parser_get_cmd(CMD_HELLO, NULL) == ERR_BAD_FORMAT, "get_cmd NULL out_cmd");
}

/* ================= 3. TEST HELLO ================= */
static void test_parse_hello(void) {
    char buf[256];
    char *parts[MAX_PARSER_PARTS];
    int count = 0;
    char app_id[MAX_APP_ID_LEN];
    char password[MAX_PASSWORD_LEN];

    /* Bình thường */
    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) == PROTO_OK &&
          strcmp(app_id, "APP-001") == 0 && strcmp(password, "123456") == 0,
          "hello normal");

    /* Biên số lượng trường & version */
    CHECK(parser_parse_hello(NULL, 4, app_id, sizeof(app_id), password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello NULL parts");

    make_buf(buf, sizeof(buf), "HELLO|1|APP-001");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello count < 4");

    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456|EXTRA");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello count > 4");

    make_buf(buf, sizeof(buf), "HELLO|0|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) ==
          ERR_UNSUPPORTED_VERSION, "hello version 0");

    make_buf(buf, sizeof(buf), "HELLO|2|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) ==
          ERR_UNSUPPORTED_VERSION, "hello version 2");

    /* Biên trường rỗng & buffer size */
    make_buf(buf, sizeof(buf), "HELLO|1||123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello empty app_id");

    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello empty password");

    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, 0, password, sizeof(password)) == ERR_BAD_FORMAT,
          "hello zero app_id_size");

    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), password, 0) == ERR_BAD_FORMAT,
          "hello zero password_size");

    char exact_app[8]; /* strlen("APP-001") == 7 -> cần tối thiểu 8 byte */
    char exact_pass[7]; /* strlen("123456") == 6 -> cần tối thiểu 7 byte */
    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, exact_app, sizeof(exact_app), exact_pass, sizeof(exact_pass)) == PROTO_OK &&
          strcmp(exact_app, "APP-001") == 0 && strcmp(exact_pass, "123456") == 0,
          "hello exact fit app_id and password");

    char short_app[7];
    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, short_app, sizeof(short_app), password, sizeof(password)) ==
          ERR_BAD_FORMAT, "hello too short app_id");

    char short_pass[6];
    make_buf(buf, sizeof(buf), "HELLO|1|APP-001|123456");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_hello(parts, count, app_id, sizeof(app_id), short_pass, sizeof(short_pass)) ==
          ERR_BAD_FORMAT, "hello too short password");
}

/* ================= 4. TEST GET_INFO & req_id boundary ================= */
static void test_parse_get_info_and_req_id(void) {
    char buf[256];
    char *parts[MAX_PARSER_PARTS];
    int count = 0;
    uint32_t req_id = 0;
    char token[MAX_TOKEN_LEN];

    /* Bình thường */
    make_buf(buf, sizeof(buf), "GET_INFO|2|TOK_ABC");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == PROTO_OK &&
          req_id == 2 && strcmp(token, "TOK_ABC") == 0,
          "get_info normal req_id=2");

    make_buf(buf, sizeof(buf), "GET_INFO|125|TOK_ABC");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == PROTO_OK &&
          req_id == 125, "get_info normal req_id=125");

    /* Biên req_id hợp lệ: 2 và UINT32_MAX */
    make_buf(buf, sizeof(buf), "GET_INFO|4294967295|TOK_ABC");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == PROTO_OK &&
          req_id == UINT32_MAX, "get_info boundary UINT32_MAX");

    /* Biên req_id không hợp lệ */
    const char *bad_ids[] = {
        "GET_INFO|0|TOK_ABC",
        "GET_INFO|1|TOK_ABC",
        "GET_INFO|4294967296|TOK_ABC",
        "GET_INFO|99999999999999999999999999|TOK_ABC",
        "GET_INFO|-2|TOK_ABC",
        "GET_INFO|+2|TOK_ABC",
        "GET_INFO||TOK_ABC",
        "GET_INFO| 2|TOK_ABC",
        "GET_INFO|2 |TOK_ABC",
        "GET_INFO|0x2|TOK_ABC"
    };
    for (size_t i = 0; i < sizeof(bad_ids) / sizeof(bad_ids[0]); i++) {
        make_buf(buf, sizeof(buf), bad_ids[i]);
        parser_split(buf, parts, &count);
        CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == ERR_BAD_FORMAT,
              bad_ids[i]);
    }

    /* Biên tham số khác */
    CHECK(parser_parse_get_info(NULL, 3, &req_id, token, sizeof(token)) == ERR_BAD_FORMAT,
          "get_info NULL parts");
    make_buf(buf, sizeof(buf), "GET_INFO|2|TOK_ABC");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, NULL, token, sizeof(token)) == ERR_BAD_FORMAT,
          "get_info NULL request_id");
    CHECK(parser_parse_get_info(parts, count, &req_id, token, 0) == ERR_BAD_FORMAT,
          "get_info zero token_size");

    make_buf(buf, sizeof(buf), "GET_INFO|2|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == ERR_BAD_FORMAT,
          "get_info empty token");

    make_buf(buf, sizeof(buf), "GET_INFO|2|TOK_ABC|EXTRA");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) == ERR_BAD_FORMAT,
          "get_info count > 3");
}

/* ================= 5. TEST SET_PARAM, CONTROL, MANUAL, CHANGE_PASSWORD ================= */
static void test_other_commands(void) {
    char buf[256];
    char *parts[MAX_PARSER_PARTS];
    int count = 0;
    uint32_t req_id = 0;
    char f1[MAX_TOKEN_LEN], f2[MAX_VALUE_LEN], f3[MAX_VALUE_LEN];

    /* --- SET_PARAM --- */
    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1|HMIN|30.5");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          req_id == 3 && strcmp(f1, "TOK1") == 0 && strcmp(f2, "HMIN") == 0 && strcmp(f3, "30.5") == 0,
          "set_param normal float");

    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1|SCHEDULE|06:00,17:30");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          strcmp(f3, "06:00,17:30") == 0, "set_param normal schedule");

    CHECK(parser_parse_set_param(NULL, 5, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "set_param NULL parts");
    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1|HMIN|30.5");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, NULL, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "set_param NULL request_id");
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, 0) == ERR_BAD_FORMAT,
          "set_param zero value_size");

    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1||30");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "set_param empty key rejected");

    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1|HMIN|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "set_param empty value rejected");

    make_buf(buf, sizeof(buf), "SET_PARAM|3|TOK1|HMIN");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_set_param(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "set_param count < 5 rejected");

    /* --- CONTROL --- */
    make_buf(buf, sizeof(buf), "CONTROL|4|TOK1|POWER|ON");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_control(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          req_id == 4 && strcmp(f2, "POWER") == 0 && strcmp(f3, "ON") == 0,
          "control normal ON");

    make_buf(buf, sizeof(buf), "CONTROL|4|TOK1|POWER|OFF");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_control(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          strcmp(f3, "OFF") == 0, "control normal OFF");

    CHECK(parser_parse_control(NULL, 5, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "control NULL parts");

    make_buf(buf, sizeof(buf), "CONTROL|4|TOK1|POWER|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_control(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "control empty value rejected");

    /* --- MANUAL --- */
    make_buf(buf, sizeof(buf), "MANUAL|5|TOK1|PUMP_ON|-");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_manual(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          req_id == 5 && strcmp(f2, "PUMP_ON") == 0 && strcmp(f3, "-") == 0,
          "manual normal dash args");

    make_buf(buf, sizeof(buf), "MANUAL|5|TOK1|FERTILIZE|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_manual(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          req_id == 5 && strcmp(f2, "FERTILIZE") == 0 && strcmp(f3, "") == 0,
          "manual boundary empty args allowed");

    make_buf(buf, sizeof(buf), "MANUAL|5|TOK1||-");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_manual(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "manual empty action rejected");

    make_buf(buf, sizeof(buf), "MANUAL|5|TOK1|PUMP_ON|A|B");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_manual(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "manual extra pipe in args rejected");

    /* --- CHANGE_PASSWORD --- */
    make_buf(buf, sizeof(buf), "CHANGE_PASSWORD|6|TOK1|oldpass|newpass");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_change_password(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == PROTO_OK &&
          req_id == 6 && strcmp(f2, "oldpass") == 0 && strcmp(f3, "newpass") == 0,
          "change_password normal");

    make_buf(buf, sizeof(buf), "CHANGE_PASSWORD|6|TOK1||newpass");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_change_password(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "change_password empty old_password rejected");

    make_buf(buf, sizeof(buf), "CHANGE_PASSWORD|6|TOK1|oldpass|");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_change_password(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "change_password empty new_password rejected");

    make_buf(buf, sizeof(buf), "CHANGE_PASSWORD|6|TOK1|oldpass|newpass|EXTRA");
    parser_split(buf, parts, &count);
    CHECK(parser_parse_change_password(parts, count, &req_id, f1, sizeof(f1), f2, sizeof(f2), f3, sizeof(f3)) == ERR_BAD_FORMAT,
          "change_password count > 5 rejected");
}

int main(void) {
    test_split();
    test_get_cmd();
    test_parse_hello();
    test_parse_get_info_and_req_id();
    test_other_commands();

    printf("Passed: %d, Failed: %d\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}