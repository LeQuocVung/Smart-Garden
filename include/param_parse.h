#ifndef PARAM_PARSE_H
#define PARAM_PARSE_H

/* Doc gia tri tham so mot cach chat che (file 031 muc 9.2, file 00 muc 3.7).
 * Tat ca tra 0 neu hop le, -1 neu sai. Khong chap nhan chuoi rong,
 * ky tu thua, NaN/Inf hoac gia tri ngoai mien. */
int parse_double_range(const char *s, double min, double max, double *out);
int parse_int_range(const char *s, long min, long max, int *out);
int parse_on_off(const char *s, int *out);
/* Dung dinh dang HH:MM (2 chu so moi phan), 00:00 - 23:59 */
int parse_hhmm(const char *s, int *hour, int *minute);

#endif // PARAM_PARSE_H
