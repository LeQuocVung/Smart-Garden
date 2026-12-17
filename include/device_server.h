#ifndef DEVICE_SERVER_H
#define DEVICE_SERVER_H

#include "device_config.h"
#include "auth.h"
#include "device_logic.h"
#include "discovery.h"
#include "dispatcher.h"
#include "framing.h"
#include "logger.h"
#include "parser.h"
#include "protocol.h"
#include "worker_pool.h"

int device_server_start(int tcp_port);
int device_server_start_with_config(const DeviceConfig *init_cfg);
void device_server_stop(void);

#endif 