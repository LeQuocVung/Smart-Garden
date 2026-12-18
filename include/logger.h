#ifndef LOGGER_H
#define LOGGER_H

// Ghi log ra file logs/<device_id>.log (moi thiet bi mot file, file 00 muc 13)
void log_event(const char *device_id, const char *source, const char *event, const char *result);

// Dat Device ID cua tien trinh; goi mot lan khi khoi tao thiet bi
void logger_set_device_id(const char *device_id);

// Ghi log vao file cua thiet bi da dat bang logger_set_device_id()
void log_dev(const char *source, const char *event, const char *result);

#endif // LOGGER_H
