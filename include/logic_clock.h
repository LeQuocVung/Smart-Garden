#ifndef LOGIC_CLOCK_H
#define LOGIC_CLOCK_H

#include <time.h>

/*
 * Nguon thoi gian cua Device Logic (file 031 muc 4.4, file 00 muc 3.9):
 * - logic_mono_now(): so giay theo CLOCK_MONOTONIC, dung cho moi thoi luong
 *   (timer bom, chu ky bon, override, tuoi mau, chu ky lay mau).
 * - logic_wall_now(): gio he thong, chi dung cho LAST_UPDATE, lich va log.
 * Test co the thay file nay bang dong ho gia de chay nhanh.
 */
time_t logic_mono_now(void);
time_t logic_wall_now(void);

#endif // LOGIC_CLOCK_H
