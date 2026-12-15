#ifndef SMART_GARDEN_APP_IDENTITY_H
#define SMART_GARDEN_APP_IDENTITY_H

#include "protocol.h"

#define APP_ID_CAPACITY MAX_APP_ID_LEN

/* Load or create data/app_id.conf. On failure returns -1 and sets errno. */
int app_identity_load(char output[APP_ID_CAPACITY]);

#endif
