#define _POSIX_C_SOURCE 200809L
#include "device_menu.h"
#include "cli.h"
#include "command_handler.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static int read_password(const char *prompt, char *text, size_t capacity)
{
    struct termios saved;
    int terminal = isatty(STDIN_FILENO);
    if (terminal) {
        if (tcgetattr(STDIN_FILENO, &saved) != 0) {
            return 0;
        }
        struct termios hidden = saved;
        hidden.c_lflag &= ~(tcflag_t)ECHO;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &hidden) != 0) {
            return 0;
        }
    }
    int ok = cli_read_line(prompt, text, capacity) == 1;
    if (terminal) {
        if (tcsetattr(STDIN_FILENO, TCSANOW, &saved) != 0) {
            ok = 0;
        }
        putchar('\n');
    }
    return ok;
}

static void change_password(ClientSession *session)
{
    char old[MAX_PASSWORD_LEN], replacement[MAX_PASSWORD_LEN], confirm[MAX_PASSWORD_LEN];
    if (read_password("Current password: ", old, sizeof old) &&
        read_password("New password: ", replacement, sizeof replacement) &&
        read_password("Confirm: ", confirm, sizeof confirm) && !strcmp(replacement, confirm)) {
        ClientCommand command = {CLIENT_CHANGE_PASSWORD, old, replacement};
        show_command_result(session, &command);
    } else {
        puts("Password entry cancelled or confirmation differs.");
    }
    client_clear_secret(old, sizeof old);
    client_clear_secret(replacement, sizeof replacement);
    client_clear_secret(confirm, sizeof confirm);
}

static int compatible_threshold(ClientSession *session, const char *key, const char *value)
{
    if (strcmp(key, "HMIN") && strcmp(key, "HMAX")) {
        return 1;
    }
    const ClientCommand info = {.type = CLIENT_GET_INFO};
    ClientReply reply;
    char field[64];
    double other, candidate;
    int minimum = !strcmp(key, "HMIN");
    if (client_send_request(session, &info, &reply) != CLIENT_OK ||
        reply.type != CLIENT_REPLY_INFO ||
        !info_value(reply.data, minimum ? "HMAX" : "HMIN", field, sizeof field) ||
        !client_number(field, &other) || !client_number(value, &candidate)) {
        return 0;
    }
    return minimum ? candidate < other : other < candidate;
}

static void configure(ClientSession *session, DeviceType type)
{
    size_t count;
    const char *const *keys = device_parameters(type, &count);
    for (size_t i = 0; i < count; ++i) {
        printf("%zu. %s\n", i + 1, keys[i]);
    }
    int choice;
    if (cli_choose("Parameter (0 back): ", (int)count, &choice) != 1 || !choice) {
        return;
    }
    const char *key = keys[choice - 1];
    char value[MAX_VALUE_LEN];
    if (cli_read_line("Value: ", value, sizeof value) != 1 || !parameter_valid(type, key, value) ||
        !compatible_threshold(session, key, value)) {
        puts("Invalid value or current thresholds unavailable.");
        return;
    }
    ClientCommand command = {CLIENT_SET_PARAM, key, value};
    show_command_result(session, &command);
}

static void manual(ClientSession *session, DeviceType type)
{
    int fertilizer = type == DEVICE_FERTILIZER;
    const char *prompt = fertilizer ? "1. Fertilize now  0. Back: " : "1. On  2. Off  0. Back: ";
    int choice;
    int status = cli_choose(prompt, fertilizer ? 1 : 2, &choice);
    if (status != 1 || !choice) {
        if (!status) {
            puts("Invalid choice.");
        }
        return;
    }
    const char *action = "FERTILIZE";
    if (type == DEVICE_IRRIGATION) {
        action = choice == 1 ? "PUMP_ON" : "PUMP_OFF";
    } else if (type == DEVICE_LIGHT) {
        action = choice == 1 ? "LIGHT_ON" : "LIGHT_OFF";
    }
    ClientCommand command = {CLIENT_MANUAL, action, "-"};
    show_command_result(session, &command);
}

/* Letters keep these commands apart from the numbered garden menu. */
static int choose_key(const char *keys, char *key)
{
    char input[32];
    int status = cli_read_line("Select (0 back): ", input, sizeof input);
    if (status != 1) {
        return status;
    }
    *key = (char)toupper((unsigned char)input[0]);
    return input[1] == '\0' && strchr(keys, *key) != NULL;
}

void device_menu(DeviceManager *manager, const DeviceRecord *device, const char *app_id)
{
    ClientSession *session = device_manager_session(manager, device->device_id, 1);
    if (!session) {
        puts("Could not allocate device session.");
        return;
    }
    for (;;) {
        int connected = client_is_connected(session);
        printf("\n%s  %s:%d  %s\n", device->device_id, device->ip_address, device->tcp_port,
               connected ? "connected" : "offline");
        if (connected) {
            printf("I. Info  N. Power on  F. Power off  C. Configure%s\n",
                   device->type == DEVICE_SENSOR ? "" : "  M. Manual control");
            puts("P. Change password  D. Disconnect");
        } else {
            puts("L. Log in");
        }
        char key;
        const char *keys = !connected ? "0L" : device->type == DEVICE_SENSOR ? "0INFCPD" : "0INFCMPD";
        int read = choose_key(keys, &key);
        if (read < 0 || (read == 1 && key == '0')) {
            return;
        }
        if (!read) {
            puts("Invalid choice.");
            continue;
        }
        if (!connected) {
            char password[MAX_PASSWORD_LEN];
            if (read_password("Password: ", password, sizeof password)) {
                puts(client_status_text(client_authenticate(session, device, app_id, password)));
            }
            client_clear_secret(password, sizeof password);
        } else if (key == 'D') {
            disconnect_device(session);
        } else if (key == 'C') {
            configure(session, device->type);
        } else if (key == 'P') {
            change_password(session);
        } else if (key == 'M') {
            manual(session, device->type);
        } else {
            ClientCommand command = {.type = CLIENT_GET_INFO};
            if (key != 'I') {
                command = (ClientCommand){CLIENT_CONTROL, "POWER", key == 'N' ? "ON" : "OFF"};
            }
            show_command_result(session, &command);
        }
    }
}
