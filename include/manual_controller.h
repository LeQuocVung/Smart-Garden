#ifndef MANUAL_CONTROLLER_H
#define MANUAL_CONTROLLER_H

#include "protocol.h"

/* Ap dung lenh MANUAL (file 031 muc 11, 16.8):
 * - action rong -> -1; tham so khac "-" hoac rong -> -1;
 * - action khong thuoc loai thiet bi (Sensor khong co MANUAL) -> -2;
 * - thiet bi tat nguon hoac dang ban -> -4;
 * - thanh cong: thuc hien ngay va bat Manual Override MANUAL_OVERRIDE_SEC. */
int manual_controller_apply(DeviceType type, const char *action, const char *argument);

#endif // MANUAL_CONTROLLER_H
