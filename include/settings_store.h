#ifndef SETTINGS_STORE_H
#define SETTINGS_STORE_H

#include <stddef.h>

/* Luu tham so runtime cua thiet bi (file 00 muc 4.6, file 031 muc 13).
 * Mac dinh: data/devices/<device_id>/settings.conf */

// Duong dan mac dinh; 0 neu thanh cong
int settings_default_path(const char *device_id, char *out, size_t cap);

// Tao cac thu muc cha cua path (giong mkdir -p). 0 neu thanh cong, -1 neu loi.
int settings_make_parent_dirs(const char *path);

// Ghi noi dung vao path: tao thu muc cha, ghi path.tmp, fsync roi rename de
// file cu khong bi hong neu ghi do dang. 0 neu thanh cong, -1 neu loi.
int settings_save(const char *path, const char *content);

#endif // SETTINGS_STORE_H
