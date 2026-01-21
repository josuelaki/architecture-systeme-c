#ifndef READWRITE_H
#define READWRITE_H

#include <stdint.h>

uint16_t read_uint16(int fd);
uint32_t read_uint32(int fd);
uint64_t read_uint64(int fd);
void stdconcat(const char *enfant, int fd);
void write_times_exitcodes(const char *path, int exitcode);
int uint64_to_minute(uint64_t minute);
int uint32_to_hour(uint32_t heure);
int uint8_to_day(uint8_t jour);
uint8_t uint8_string(const char *str);
uint32_t uint32_string(const char *str);
uint64_t uint64_string(const char *str);

#endif