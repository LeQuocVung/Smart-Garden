#ifndef AUTOMATIC_CONTROLLER_H
#define AUTOMATIC_CONTROLLER_H

#include "protocol.h"

/* Dieu phoi tu dong (file 031 muc 11.3, 16.7).
 * Thu tu uu tien: tat nguon > lenh tay dang override > tu dong > cho. */

// 1 neu thuat toan tu dong duoc chay: nguon bat, che do tu dong bat
// (AUTO_ENABLED hoac SCHEDULE_ENABLED) va het Manual Override.
int automatic_controller_allowed(int auto_enabled);

// Goi moi SCHEDULER_TICK_SEC tu device_logic_update(): den ky lay mau,
// het thoi luong bom/bon, den moc lich thi goi module tuong ung.
void automatic_controller_tick(DeviceType type);

#endif // AUTOMATIC_CONTROLLER_H
