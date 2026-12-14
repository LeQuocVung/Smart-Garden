#ifndef DISCOVERY_H
#define DISCOVERY_H

#include "device_config.h"
#include "protocol.h"
#include "logger.h"
#include "parser.h"
#define DISCOVERY_BUF_SIZE 512
typedef struct DiscoveryServer DiscoveryServer;

DiscoveryServer *discovery_start(DeviceConfig *cfg);

void discovery_stop(DiscoveryServer *srv);

#endif 