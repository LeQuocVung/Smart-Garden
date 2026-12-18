#ifndef DEVICE_LOGIC_H
#define DEVICE_LOGIC_H

#include <stddef.h>
#include "device_config.h"
#include "sensor_snapshot.h"

/* Ma ket qua cua moi ham device_logic_* (file 011 muc 7.4).
 * Dispatcher cua Nguoi 1 doi sang response protocol tuong ung. */
#define DL_OK                 0  /* OK                                  */
#define DL_ERR_INVALID_ARG   -1  /* ERROR|id|INVALID_ARGUMENT|...       */
#define DL_ERR_UNSUPPORTED   -2  /* ERROR|id|UNSUPPORTED_COMMAND|...    */
#define DL_ERR_INTERNAL      -3  /* ERROR|id|INTERNAL_ERROR|...         */
#define DL_ERR_INVALID_STATE -4  /* ERROR|id|INVALID_STATE|...          */

int device_logic_init(const DeviceConfig *config);
int device_logic_get_info(char *buffer, size_t capacity);
int device_logic_set_power(int enabled);
int device_logic_set_param(const char *key, const char *value);
/* Dung khi doc file khoi dong: nhan them key chi danh cho khoi dong
 * (SENSOR_SOURCE_ID; Sensor: HUMIDITY, N, P, K, FIXTURE_HUMIDITY). */
int device_logic_set_startup_param(const char *key, const char *value);
int device_logic_manual(const char *action, const char *argument);
/* Giai thich vi sao lenh MANUAL vua bi tu choi voi DL_ERR_INVALID_STATE. */
void device_logic_manual_reason(char *out, size_t capacity);
int device_logic_apply_snapshot(const SensorSnapshot *sample);
void device_logic_update(void);
void device_logic_cleanup(void);

#endif // DEVICE_LOGIC_H
