<<<<<<< HEAD
#ifndef FRAMING_H
#define FRAMING_H

#include <stddef.h>
#include <sys/time.h>

int framing_set_io_timeout(int fd, int timeout_sec);

int send_all(int fd, const void *buffer, size_t length);
int recv_all(int fd, void *buffer, size_t length);

int send_frame(int fd, const char *payload);
int recv_frame(int fd, char *buffer, size_t capacity);

=======
#ifndef FRAMING_H
#define FRAMING_H

#include <stddef.h>

int framing_set_io_timeout(int fd, int timeout_sec);

int send_all(int fd, const void *buffer, size_t length);
int recv_all(int fd, void *buffer, size_t length);

int send_frame(int fd, const char *payload);
int recv_frame(int fd, char *buffer, size_t capacity);

>>>>>>> origin/Hoang1
#endif