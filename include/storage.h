#ifndef SMART_GARDEN_STORAGE_H
#define SMART_GARDEN_STORAGE_H

#include "garden.h"

/* Load into an empty manager. Returns the number of skipped records, or -1 on I/O error. */
int storage_load(GardenManager *manager);
/* Save a complete snapshot. The previous file survives a failed write. */
int storage_save(const GardenManager *manager);

#endif
