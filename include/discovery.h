#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <stdint.h>
#include "device_config.h"
#include "protocol.h"
#include "discovery.h"
#include "logger.h"
#include "parser.h"

#define DISCOVERY_PORT 37020
#define DISCOVERY_BUF_SIZE 512

typedef struct DiscoveryServer DiscoveryServer;

DiscoveryServer *discovery_start(DeviceConfig *config);
DiscoveryServer *discovery_start_with_port(DeviceConfig *config, uint16_t custom_tcp_port);
void discovery_stop(DiscoveryServer *server);

#endif 