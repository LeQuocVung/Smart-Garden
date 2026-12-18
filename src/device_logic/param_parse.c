#include "param_parse.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int parse_double_range(const char *s, double min, double max, double *out) {
    if (!s || !out || s[0] == '\0' || isspace((unsigned char)s[0])) return -1;
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || end == s || *end != '\0') return -1;
    if (!isfinite(v) || v < min || v > max) return -1;
    *out = v;
    return 0;
}

int parse_int_range(const char *s, long min, long max, int *out) {
    if (!s || !out || s[0] == '\0' || isspace((unsigned char)s[0])) return -1;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return -1;
    if (v < min || v > max) return -1;
    *out = (int)v;
    return 0;
}

int parse_on_off(const char *s, int *out) {
    if (!s || !out) return -1;
    if (strcmp(s, "ON") == 0) { *out = 1; return 0; }
    if (strcmp(s, "OFF") == 0) { *out = 0; return 0; }
    return -1;
}

int parse_hhmm(const char *s, int *hour, int *minute) {
    if (!s || !hour || !minute || strlen(s) != 5) return -1;
    if (!isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1]) || s[2] != ':' ||
        !isdigit((unsigned char)s[3]) || !isdigit((unsigned char)s[4])) return -1;
    int h = (s[0] - '0') * 10 + (s[1] - '0');
    int m = (s[3] - '0') * 10 + (s[4] - '0');
    if (h > 23 || m > 59) return -1;
    *hour = h;
    *minute = m;
    return 0;
}
