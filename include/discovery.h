#ifndef DISCOVERY_H
#define DISCOVERY_H

#include "protocol.h"
#include "parser.h"
#include <stddef.h>
#include <stdint.h>

typedef struct DiscoveryServer DiscoveryServer;

typedef struct {
    uint16_t udp_port;                    
    uint16_t tcp_port;                      
    DeviceType device_type;                
    char device_id[MAX_DEVICE_ID_LEN];     
    char device_name[MAX_DEVICE_NAME_LEN];  
} DiscoveryConfig;

DiscoveryServer *discovery_start(const DiscoveryConfig *cfg);

void discovery_stop(DiscoveryServer *srv);

#endif 