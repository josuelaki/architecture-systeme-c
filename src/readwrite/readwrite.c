#include "readwrite.h"
#include <unistd.h>
#include <stdio.h>
#include <endian.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include "types.h"
#include <stdlib.h> 
#include <errno.h>

//read du erraid

uint16_t read_uint16(int fd) {
    uint16_t be;
    size_t off = 0;
    uint8_t *p = (uint8_t*)&be;

    while (off < 2) {
        ssize_t r = read(fd, p + off, 2 - off);
        if (r < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (r == 0) return 0;
        off += (size_t)r;
    }
    return be16toh(be);
} // Lecture de 2 octets et conversion en endianness hôte.

uint32_t read_uint32(int fd) {
    uint32_t be;
    size_t off = 0;
    uint8_t *p = (uint8_t*)&be;

    while (off < 4) {
        ssize_t r = read(fd, p + off, 4 - off);
        if (r < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (r == 0) return 0;
        off += (size_t)r;
    }
    return be32toh(be);
}

uint64_t read_uint64(int fd) {
    uint64_t be;
    size_t off = 0;
    uint8_t *p = (uint8_t*)&be;

    while (off < 8) {
        ssize_t r = read(fd, p + off, 8 - off);
        if (r < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (r == 0) return 0;
        off += (size_t)r;
    }
    return be64toh(be);
}

void stdconcat(const char *enfant, int fd){
   int fd_enfant = open(enfant, O_RDONLY);
   if(fd_enfant < 0){
    return;
   } 
   char buf[MAX_PS];
   ssize_t r;
   while((r = read(fd_enfant, buf, sizeof(buf))) > 0){
        write(fd, buf, r);
   }
   close(fd_enfant);
}

void write_times_exitcodes(const char *path, int exitcode) {
    uint64_t actuel = (uint64_t)time(NULL); 
    uint16_t code = (uint16_t)exitcode;  

    uint64_t actuel_be = htobe64(actuel);
    uint16_t code_be = htobe16(code);

    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0777);
    if (fd >= 0) {
        write(fd, &actuel_be, sizeof(actuel_be));   // 8 octets
        write(fd, &code_be, sizeof(code_be)); // 2 octets
        close(fd);
    }
}
   
int uint64_to_minute(uint64_t minute) {
    for (int i = 0; i < 60; i++) if ((minute >> i) & 1) return i;
    return 0;
}

int uint32_to_hour(uint32_t heure) {
    for (int i = 0; i < 24; i++) if ((heure >> i) & 1) return i;
    return 0;
}

int uint8_to_day(uint8_t jour) {
    for (int i = 0; i < 7; i++) if ((jour >> i) & 1) return i;
    return 0; 
}

uint64_t uint64_string(const char *str) {
    if (strcmp(str, "*") == 0) return 0x0FFFFFFFFFFFFFFF; 

    uint64_t minute = 0;
    const char *p = str;

    while (*p) {
        int val = atoi(p); 
        if (val >= 0 && val <= 59) {
            minute |= (1ULL << val); 
        }
        
        while (*p && *p != ',') p++;
        if (*p == ',') p++; 
    }
    return minute;
}

uint32_t uint32_string(const char *str) {
    if (strcmp(str, "*") == 0) return 0x00FFFFFF;

    uint32_t heure = 0;
    const char *p = str;

    while (*p) {
        int val = atoi(p);
        if (val >= 0 && val <= 23) {
            heure |= (1 << val);
        }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
    return heure;
}

uint8_t uint8_string(const char *str) {
    if (strcmp(str, "*") == 0) return 0xFF; 

    uint8_t days = 0;
    const char *p = str;

    while (*p) {
        int val = atoi(p);
        if (val >= 0 && val < 7) {
            days |= (1 << val);
        }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
    return days;
}