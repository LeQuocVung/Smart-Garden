<<<<<<< HEAD
#include "../../include/framing.h"
#include "../../include/protocol.h"
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int has_forbidden_payload_char(const char *payload, size_t len){
    for(size_t i = 0; i < len; i++){
        if(payload[i] == '\0' || payload[i] == '\n' || payload[i] == '\r') return 1;
    }
    return 0;
}

int send_all(int fd, const void *buffer, size_t length){
    if(fd < 0 || (!buffer && length > 0)){
        return FRAME_ERR_INVALID;
    }
    const uint8_t* ptr = (const uint8_t*)buffer;
    size_t sent = 0;
    while(sent < length){
        ssize_t n = send(fd, ptr + sent, length - sent, MSG_NOSIGNAL);
        if(n > 0){
            sent += (size_t)n; 
        }
        else if(n == 0){
            return FRAME_EOF;
        }
        else{
            if(errno == EINTR) continue;
            if(errno == EAGAIN || errno == EWOULDBLOCK){
                return FRAME_ERR_TIMEOUT;
            }
            if(errno == EPIPE || errno == ECONNRESET){
                return FRAME_EOF;
            }
            return FRAME_ERR_IO;
        }
    }
    return FRAME_OK;
}

int recv_all(int fd, void *buffer, size_t length){
    if(fd < 0 || (!buffer && length > 0)){
        return FRAME_ERR_INVALID;
    }
    uint8_t *ptr = (uint8_t *)buffer;
    size_t recvd = 0;
    while(recvd < length){
        ssize_t n = recv(fd, ptr + recvd, length - recvd, 0);
        if(n > 0){
            recvd += (size_t)n;
        }
        else if(n == 0){
            return FRAME_EOF;
        }
        else{
            if(errno == EINTR){
                continue;
            }
            if(errno == EAGAIN || errno == EWOULDBLOCK){
                return FRAME_ERR_TIMEOUT;
            }
            return FRAME_ERR_IO;
        }
    }
    return FRAME_OK;
}

int send_frame(int fd, const char *payload){
    if(fd < 0 || !payload){
        return FRAME_ERR_INVALID;
    }
    size_t len = strlen(payload);
    if(len == 0 || len > MAX_PAYLOAD_SIZE){
        return FRAME_ERR_TOO_LARGE;
    }

    if(has_forbidden_payload_char(payload, len)){
        return FRAME_ERR_INVALID;
    }

    uint32_t net_len = htonl((uint32_t)len);
    int rc = send_all(fd, &net_len, TCP_FRAME_HEADER_SIZE);
    if(rc != FRAME_OK){
        return rc;
    }
    return send_all(fd, payload, len);
}

int recv_frame(int fd, char *buffer, size_t buffer_size){
    if(fd < 0 || !buffer || buffer_size < 2) return FRAME_ERR_INVALID;
    uint32_t net_len = 0;
    int rc = recv_all(fd, &net_len, TCP_FRAME_HEADER_SIZE);
    if(rc != FRAME_OK){
        return rc;
    }
    uint32_t len = ntohl(net_len);
    if(len == 0 || len > MAX_PAYLOAD_SIZE || (size_t)len + 1 > buffer_size) return FRAME_ERR_TOO_LARGE;
    rc = recv_all(fd, buffer, (size_t)len);
    if(rc != FRAME_OK){
        return rc;
    }
    buffer[len] = '\0';
    if(has_forbidden_payload_char(buffer, (size_t)len)) return FRAME_ERR_INVALID;
    return FRAME_OK;
}

int framing_set_io_timeout(int fd, int timeout_sec){
    if(fd < 0 || timeout_sec <= 0){
        return FRAME_ERR_INVALID;
    }
    struct timeval tv;
    tv.tv_sec = timeout_sec;
    tv.tv_usec = 0;
    if(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0 || setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0){
        return FRAME_ERR_IO;
    }
    return FRAME_OK;
}
=======
#include "../../include/framing.h"
#include "../../include/protocol.h"
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int has_forbidden_payload_char(const char *payload, size_t len){
    for(size_t i = 0; i < len; i++){
        if(payload[i] == '\0' || payload[i] == '\n' || payload[i] == '\r') return 1;
    }
    return 0;
}

int send_all(int fd, const void *buffer, size_t length){
    if(fd < 0 || (!buffer && length > 0)){
        return FRAME_ERR_INVALID;
    }
    const uint8_t* ptr = (const uint8_t*)buffer;
    size_t sent = 0;
    while(sent < length){
        ssize_t n = send(fd, ptr + sent, length - sent, MSG_NOSIGNAL);
        if(n > 0){
            sent += (size_t)n; 
        }
        else if(n == 0){
            return FRAME_EOF;
        }
        else{
            if(errno == EINTR) continue;
            if(errno == EAGAIN || errno == EWOULDBLOCK){
                return FRAME_ERR_TIMEOUT;
            }
            if(errno == EPIPE || errno == ECONNRESET){
                return FRAME_EOF;
            }
            return FRAME_ERR_IO;
        }
    }
    return FRAME_OK;
}

int recv_all(int fd, void *buffer, size_t length){
    if(fd < 0 || (!buffer && length > 0)){
        return FRAME_ERR_INVALID;
    }
    uint8_t *ptr = (uint8_t *)buffer;
    size_t recvd = 0;
    while(recvd < length){
        ssize_t n = recv(fd, ptr + recvd, length - recvd, 0);
        if(n > 0){
            recvd += (size_t)n;
        }
        else if(n == 0){
            return FRAME_EOF;
        }
        else{
            if(errno == EINTR){
                continue;
            }
            if(errno == EAGAIN || errno == EWOULDBLOCK){
                return FRAME_ERR_TIMEOUT;
            }
            return FRAME_ERR_IO;
        }
    }
    return FRAME_OK;
}

int send_frame(int fd, const char *payload){
    if(fd < 0 || !payload){
        return FRAME_ERR_INVALID;
    }
    size_t len = strlen(payload);
    if(len == 0 || len > MAX_PAYLOAD_SIZE){
        return FRAME_ERR_TOO_LARGE;
    }

    if(has_forbidden_payload_char(payload, len)){
        return FRAME_ERR_INVALID;
    }

    uint32_t net_len = htonl((uint32_t)len);
    int rc = send_all(fd, &net_len, TCP_FRAME_HEADER_SIZE);
    if(rc != FRAME_OK){
        return rc;
    }
    return send_all(fd, payload, len);
}

int recv_frame(int fd, char *buffer, size_t buffer_size){
    if(fd < 0 || !buffer || buffer_size < 2) return FRAME_ERR_INVALID;
    uint32_t net_len = 0;
    int rc = recv_all(fd, &net_len, TCP_FRAME_HEADER_SIZE);
    if(rc != FRAME_OK){
        return rc;
    }
    uint32_t len = ntohl(net_len);
    if(len == 0 || len > MAX_PAYLOAD_SIZE || (size_t)len + 1 > buffer_size) return FRAME_ERR_TOO_LARGE;
    rc = recv_all(fd, buffer, (size_t)len);
    if(rc != FRAME_OK){
        return rc;
    }
    buffer[len] = '\0';
    if(has_forbidden_payload_char(buffer, (size_t)len)) return FRAME_ERR_INVALID;
    return FRAME_OK;
}

int framing_set_io_timeout(int fd, int timeout_sec){
    if(fd < 0 || timeout_sec <= 0){
        return FRAME_ERR_INVALID;
    }
    struct timeval tv;
    tv.tv_sec = timeout_sec;
    tv.tv_usec = 0;
    if(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0 || setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0){
        return FRAME_ERR_IO;
    }
    return FRAME_OK;
}
>>>>>>> origin/Hoang1
