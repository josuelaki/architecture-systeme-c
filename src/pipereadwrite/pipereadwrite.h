#ifndef PIPEREADWRITE_H
#define PIPEREADWRITE_H
#include <stdint.h>
#include <stddef.h>

int write_u8(int fd, uint8_t v);
int write_u16(int fd, uint16_t v);
int write_u32(int fd, uint32_t v);
int write_u64(int fd, uint64_t v);
int read_u8(int fd, uint8_t *v);
int read_u16(int fd, uint16_t *v);
int read_u32(int fd, uint32_t *v);
int read_u64(int fd, uint64_t *v);
int write_perf(int fd, const void *buf, size_t count);
int read_perf(int fd, void *buf, size_t count);
int write_str(int fd, const char *str);
int read_str(int fd, char **str);
int write_i64(int fd, int64_t v);
int read_i64(int fd, int64_t *v);
#endif