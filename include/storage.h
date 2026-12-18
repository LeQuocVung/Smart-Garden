#ifndef SMART_GARDEN_STORAGE_H
#define SMART_GARDEN_STORAGE_H

#include "garden.h"

#include <sys/stat.h>
#include <time.h>

/* Identifies one saved version of the file. All zero means there is no file. */
typedef struct {
    dev_t device;
    ino_t inode;
    off_t size;
    struct timespec modified;
} StorageVersion;

/* Load into an empty manager. Returns the number of skipped records, or -1 on I/O error. */
int storage_load(GardenManager *manager, StorageVersion *version);
/* 1 if the file differs from version, for example saved by another controller. */
int storage_changed(const StorageVersion *version);
/* Save a complete snapshot and update version. The previous file survives a failed write.
 * Fails with ESTALE instead of overwriting a version the caller has not loaded. */
int storage_save(const GardenManager *manager, StorageVersion *version);

#endif
