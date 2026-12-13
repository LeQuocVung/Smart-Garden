#ifndef LOGGER_H
#define LOGGER_H

// Ghi log ra file logs/<device_id>.log
void log_event(const char *device_id, const char *source, const char *event, const char *result);

#endif // LOGGER_H