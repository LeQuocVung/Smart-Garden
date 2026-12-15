#include "manual_controller.h"
#include "device_logic.h"
#include "device_state.h"
#include "irrigation.h"
#include "fertilizer.h"
#include "light.h"
#include "logger.h"
#include <string.h>

typedef enum {
    ACT_NONE = 0,
    ACT_PUMP_ON,
    ACT_PUMP_OFF,
    ACT_FERTILIZE,
    ACT_LIGHT_ON,
    ACT_LIGHT_OFF
} ManualAction;

// Action hop le cua tung loai thiet bi (file 00 muc 3.7)
static ManualAction lookup_action(DeviceType type, const char *action) {
    switch (type) {
        case DEVICE_IRRIGATION:
            if (strcmp(action, MANUAL_ACT_PUMP_ON) == 0) return ACT_PUMP_ON;
            if (strcmp(action, MANUAL_ACT_PUMP_OFF) == 0) return ACT_PUMP_OFF;
            break;
        case DEVICE_FERTILIZER:
            if (strcmp(action, MANUAL_ACT_FERTILIZE) == 0) return ACT_FERTILIZE;
            break;
        case DEVICE_LIGHT:
            if (strcmp(action, MANUAL_ACT_LIGHT_ON) == 0) return ACT_LIGHT_ON;
            if (strcmp(action, MANUAL_ACT_LIGHT_OFF) == 0) return ACT_LIGHT_OFF;
            break;
        default:
            break; // Sensor khong ho tro MANUAL
    }
    return ACT_NONE;
}

static int run_action(ManualAction act) {
    switch (act) {
        case ACT_PUMP_ON:   return irrigation_manual_pump(1);
        case ACT_PUMP_OFF:  return irrigation_manual_pump(0);
        case ACT_FERTILIZE: return fertilizer_manual_fertilize();
        case ACT_LIGHT_ON:  return light_manual_light(1);
        case ACT_LIGHT_OFF: return light_manual_light(0);
        default:            return DL_ERR_UNSUPPORTED;
    }
}

int manual_controller_apply(DeviceType type, const char *action, const char *argument) {
    if (!action || action[0] == '\0') return DL_ERR_INVALID_ARG;
    // Cac action hien co khong co tham so: chi nhan "-" (hoac rong)
    if (argument && argument[0] != '\0' && strcmp(argument, VAL_NONE) != 0) return DL_ERR_INVALID_ARG;

    ManualAction act = lookup_action(type, action);
    if (act == ACT_NONE) return DL_ERR_UNSUPPORTED;
    if (!device_state_get_power()) {
        log_dev("MANUAL", action, "REJECTED_POWER_OFF");
        return DL_ERR_INVALID_STATE;
    }

    // Bat override truoc khi thuc hien de tu dong khong chen vao giua;
    // lenh bi tu choi (vd Fertilizer dang ban) thi tra lai thoi han cu.
    time_t previous = device_state_start_override();
    int rc = run_action(act);
    if (rc != DL_OK) {
        device_state_restore_override(previous);
        log_dev("MANUAL", action, rc == DL_ERR_INVALID_STATE ? "REJECTED_BUSY" : "FAILED");
    }
    return rc;
}
