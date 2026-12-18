#define _POSIX_C_SOURCE 200809L
#include "cli.h"
#include "app_identity.h"
#include "device_menu.h"
#include "discovery_client.h"
#include "sensor_relay.h"
#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cli_read_line(const char *prompt, char *output, size_t capacity)
{
    size_t used = 0;
    int valid = 1;
    int character;

    if (capacity == 0) {
        return 0;
    }
    fputs(prompt, stdout);
    fflush(stdout);
    while ((character = getchar()) != EOF && character != '\n') {
        if (character == '\0' || used == capacity - 1) {
            valid = 0;
        } else {
            output[used++] = (char)character;
        }
    }
    if (used > 0 && output[used - 1] == '\r') {
        --used;
    }
    output[used] = '\0';
    if (ferror(stdin) || (character == EOF && used == 0 && valid)) {
        return -1;
    }
    return valid && used != 0;
}

int cli_choose(const char *prompt, int maximum, int *choice)
{
    char input[32];
    char *end;
    int status = cli_read_line(prompt, input, sizeof input);

    if (status != 1) {
        return status;
    }
    errno = 0;
    long parsed = strtol(input, &end, 10);
    if (errno != 0 || end == input || *end != '\0' || parsed < 0 || parsed > maximum) {
        return 0;
    }
    *choice = (int)parsed;
    return 1;
}

typedef struct {
    GardenManager gardens;
    DeviceManager devices;
    SensorRelay relay;
    StorageVersion version;
    DeviceRecord discovered[MAX_GARDENS * MAX_DEVICES_PER_GARDEN];
    int found;
    int selected;
    char app_id[APP_ID_CAPACITY];
} Controller;

static void list_devices(const DeviceRecord *records, int count)
{
    for (int i = 0; i < count; ++i) {
        printf("%d. %s  %s  %s  %s:%d\n", i + 1, records[i].device_id,
               garden_device_type_name(records[i].type), records[i].device_name,
               records[i].ip_address, records[i].tcp_port);
    }
}

static int select_device(const DeviceRecord *records, int count)
{
    if (!count) {
        puts("No devices.");
        return -1;
    }
    list_devices(records, count);
    int choice;
    int status = cli_choose("Device (0 back): ", count, &choice);
    if (status == 0) {
        printf("Invalid choice. Enter 1-%d, or 0 to go back.\n", count);
    }
    return status == 1 ? choice - 1 : -1;
}

static void select_garden(Controller *app)
{
    if (!app->gardens.garden_count) {
        puts("Create a garden first.");
        return;
    }
    for (size_t i = 0; i < app->gardens.garden_count; ++i) {
        printf("%zu. %s  %s\n", i + 1, app->gardens.gardens[i].garden_id,
               app->gardens.gardens[i].garden_name);
    }
    int choice;
    int status = cli_choose("Garden (0 back): ", (int)app->gardens.garden_count, &choice);
    if (status == 0) {
        printf("Invalid choice. Enter 1-%zu, or 0 to go back.\n", app->gardens.garden_count);
    }
    if (status == 1 && choice) {
        app->selected = choice - 1;
        const Garden *garden = &app->gardens.gardens[app->selected];
        list_devices(garden->devices, (int)garden->device_count);
    }
}

/* Replace the garden list the relay reads, keeping the same garden selected. */
static int publish(Controller *app, const GardenManager *next)
{
    char selected[sizeof next->gardens[0].garden_id] = "";
    if (app->selected >= 0) {
        strcpy(selected, app->gardens.gardens[app->selected].garden_id);
    }
    sensor_relay_stop(&app->relay);
    for (size_t i = 0; i < app->gardens.garden_count; ++i) {
        const Garden *old = &app->gardens.gardens[i];
        for (size_t j = 0; j < old->device_count; ++j) {
            if (!garden_find_device(next, old->devices[j].device_id, NULL)) {
                device_manager_disconnect(&app->devices, old->devices[j].device_id);
            }
        }
    }
    app->gardens = *next;
    app->selected = -1;
    for (size_t i = 0; i < next->garden_count; ++i) {
        if (strcmp(next->gardens[i].garden_id, selected) == 0) {
            app->selected = (int)i;
        }
    }
    return sensor_relay_start(&app->relay, &app->gardens, &app->devices);
}

/* Pick up gardens saved by another controller in the same folder. */
static int reload_if_changed(Controller *app)
{
    if (!storage_changed(&app->version)) {
        return 0;
    }
    GardenManager *fresh = calloc(1, sizeof *fresh);
    if (!fresh) {
        return ENOMEM;
    }
    StorageVersion version;
    int error = 0;
    int skipped = storage_load(fresh, &version);
    if (skipped < 0) {
        perror("Reload gardens");
    } else {
        puts("Garden list changed by another controller, reloaded.");
        if (skipped) {
            printf("Skipped %d damaged garden record(s).\n", skipped);
        }
        app->version = version;
        error = publish(app, fresh);
    }
    free(fresh);
    return error;
}

/* A restarted device can come back on another address. Follow it unless it is in use. */
static int update_addresses(Controller *app)
{
    GardenManager *draft = malloc(sizeof *draft);
    if (!draft) {
        return ENOMEM;
    }
    *draft = app->gardens;
    int changed = 0;
    for (int i = 0; i < app->found; ++i) {
        const DeviceRecord *seen = &app->discovered[i];
        DeviceRecord *saved = garden_find_device(draft, seen->device_id, NULL);
        ClientSession *session = device_manager_session(&app->devices, seen->device_id, 0);
        if (saved && saved->type == seen->type && !(session && client_is_connected(session)) &&
            (strcmp(saved->ip_address, seen->ip_address) || saved->tcp_port != seen->tcp_port)) {
            strcpy(saved->ip_address, seen->ip_address);
            saved->tcp_port = seen->tcp_port;
            printf("%s is now at %s:%d.\n", saved->device_id, saved->ip_address, saved->tcp_port);
            changed = 1;
        }
    }
    int error = 0;
    if (changed) {
        if (storage_save(draft, &app->version) != 0) {
            perror("Save new address");
        } else {
            error = publish(app, draft);
        }
    }
    free(draft);
    return error;
}

static int scan(Controller *app)
{
    const char *address = getenv("GARDEN_BROADCAST");
    int found = discover_devices(app->app_id, address ? address : "255.255.255.255", app->discovered,
                                 sizeof app->discovered / sizeof app->discovered[0]);
    app->found = found < 0 ? 0 : found;
    if (found < 0) {
        perror("discovery");
        return 0;
    }
    printf("%d device(s) found.\n", found);
    for (int i = 0; i < found; ++i) {
        printf("%s  %s  %s:%d\n", app->discovered[i].device_id,
               garden_device_type_name(app->discovered[i].type), app->discovered[i].ip_address,
               app->discovered[i].tcp_port);
    }
    return update_addresses(app);
}

static int change_garden(Controller *app, GardenManager *draft, int action)
{
    char name[sizeof draft->gardens[0].garden_name];
    size_t index = (size_t)app->selected;
    int which;
    if (action == 1 || action == 6) {
        if (cli_read_line("Garden name: ", name, sizeof name) != 1) {
            return EINVAL;
        }
        return action == 1 ? garden_create(draft, name) : garden_rename(draft, index, name);
    }
    if (action == 4) {
        which = select_device(app->discovered, app->found);
        if (which < 0) {
            return ECANCELED;
        }
        const Garden *owner;
        int error = garden_add_device(draft, index, &app->discovered[which]);
        if (error == EBUSY) {
            puts("This garden already has a sensor. Each garden can have only one.");
            return ECANCELED;
        }
        if (error == EEXIST &&
            garden_find_device(draft, app->discovered[which].device_id, &owner)) {
            printf("%s is already in garden %s.\n", app->discovered[which].device_id,
                   owner->garden_name);
            return ECANCELED;
        }
        return error;
    }
    if (action == 7) {
        const Garden *garden = &draft->gardens[index];
        which = select_device(garden->devices, (int)garden->device_count);
        return which < 0 ? ECANCELED : garden_remove_device(draft, index, (size_t)which);
    }
    return garden_remove(draft, index);
}

/* Only the CLI changes membership. Publish after a successful atomic save. */
static int edit(Controller *app, int action)
{
    GardenManager *draft = malloc(sizeof *draft);
    if (!draft) {
        perror("garden update");
        return 0;
    }
    *draft = app->gardens;
    int error = change_garden(app, draft, action);
    if (!error && storage_save(draft, &app->version) != 0) {
        error = errno;
    }
    if (error) {
        if (error == ESTALE) {
            puts("Garden update: another controller just changed the list. Please try again.");
        } else if (error != ECANCELED) {
            printf("Garden update: %s\n", strerror(error));
        }
        free(draft);
        return 0;
    }
    error = publish(app, draft);
    free(draft);
    if (action == 1) {
        app->selected = (int)app->gardens.garden_count - 1;
    }
    puts("Garden saved.");
    return error;
}

static int run_menu(Controller *app)
{
    int error = sensor_relay_start(&app->relay, &app->gardens, &app->devices);
    if (error) {
        return error;
    }
    for (;;) {
        int choice;
        const Garden *garden = app->selected < 0 ? NULL : &app->gardens.gardens[app->selected];
        if (garden) {
            printf("\nGarden: %s (%zu device(s))\n", garden->garden_name, garden->device_count);
        } else {
            puts("\nGarden: (none)");
        }
        puts("1. Create garden  2. Select garden  3. Scan devices  4. Add discovered device");
        puts("5. Manage garden device  6. Rename garden  7. Remove device  8. Delete garden");
        puts("9. Inspect discovered device  0. Exit");
        int status = cli_choose("Select: ", 9, &choice);
        if (status < 0 || (status == 1 && choice == 0)) {
            sensor_relay_stop(&app->relay);
            return ferror(stdin) ? EIO : 0;
        }
        if (!status) {
            puts("Invalid choice.");
            continue;
        }
        error = reload_if_changed(app);
        if (!error && (choice == 3 || (choice == 4 && app->selected >= 0 && !app->found))) {
            error = scan(app);
        }
        if (error) {
            return error;
        }
        garden = app->selected < 0 ? NULL : &app->gardens.gardens[app->selected];
        if (choice == 3) {
            continue;
        }
        if (choice == 2) {
            select_garden(app);
        } else if (choice == 9) {
            int i = select_device(app->discovered, app->found);
            if (i >= 0) {
                device_menu(&app->devices, &app->discovered[i], app->app_id);
            }
        } else if (choice != 1 && !garden) {
            puts("Select a garden first.");
        } else if (choice == 5) {
            int i = select_device(garden->devices, (int)garden->device_count);
            if (i >= 0) {
                device_menu(&app->devices, &garden->devices[i], app->app_id);
            }
        } else {
            error = edit(app, choice);
            if (error) {
                return error;
            }
        }
    }
}

int cli_run(void)
{
    Controller *app = calloc(1, sizeof *app);
    if (!app) {
        perror("controller");
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    app->selected = -1;
    if (app_identity_load(app->app_id) != 0) {
        perror("App ID");
        goto done;
    }
    int skipped = storage_load(&app->gardens, &app->version);
    if (skipped < 0) {
        perror("Load gardens");
        goto done;
    }
    if (skipped) {
        printf("Skipped %d damaged garden record(s).\n", skipped);
    }
    int error = device_manager_init(&app->devices);
    if (!error) {
        printf("Garden Controller  %s\n", app->app_id);
        error = run_menu(app);
        device_manager_destroy(&app->devices);
    }
    if (error) {
        fprintf(stderr, "Controller: %s\n", strerror(error));
    } else {
        result = EXIT_SUCCESS;
    }
done:
    free(app);
    return result;
}
