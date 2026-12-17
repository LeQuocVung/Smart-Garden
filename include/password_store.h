#ifndef PASSWORD_STORE_H
#define PASSWORD_STORE_H

#include <stddef.h>

/* Password da doi cua thiet bi, file rieng: data/devices/<device_id>/password.conf
 * Uu tien hon password trong file khoi dong (file 00 muc 4.6). */

#define PASSWORD_LOAD_OK       0
#define PASSWORD_LOAD_NO_FILE  1   /* Chua doi password lan nao */
#define PASSWORD_LOAD_ERROR  (-1)  /* Khong doc duoc hoac file hong */

/* 0 neu thanh cong, -1 neu loi */
int password_store_path(const char *device_id, char *out, size_t cap);

/* Ghi path.tmp (quyen 0600), fsync roi rename. 0 neu thanh cong, -1 neu loi */
int password_store_save(const char *path, const char *password);

/* Tra PASSWORD_LOAD_*; chi sua out khi thanh cong */
int password_store_load(const char *path, char *out, size_t cap);

#endif
