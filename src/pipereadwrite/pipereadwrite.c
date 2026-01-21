#include "pipereadwrite.h"
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <endian.h>

int write_u8(int fd, uint8_t v)   { return write_perf(fd, &v, 1); } // Écriture d'un octet unique.

int write_u16(int fd, uint16_t v) {  
    uint16_t be_v = htobe16(v); // Conversion en Big Endian.
    return write_perf(fd, &be_v, 2); // vu qu'on a convertit on écrit juste
} 

int write_u32(int fd, uint32_t v) { 
    uint32_t be_v = htobe32(v); //
    return write_perf(fd, &be_v, 4); 
}

int write_u64(int fd, uint64_t v) { 
    uint64_t be_v = htobe64(v);
    return write_perf(fd, &be_v, 8); 
}

int read_u8(int fd, uint8_t *v) {return read_perf(fd, v, 1);} // Lecture d'un octet.

int read_u16(int fd, uint16_t *v) {
    uint16_t be_v;  // variable de stockage temporaire.
    int r = read_perf(fd, &be_v, 2); // on lit 2 octets
    if (r < 0) return -1; // retour en cas d'erreur de lecture.
    *v = be16toh(be_v); // sinon on convertit pour que le host puisse lire
    return 0;
} 

int read_u32(int fd, uint32_t *v) {
    uint32_t be_v;
    int r = read_perf(fd, &be_v, 4);
    if (r < 0) return -1;
    *v = be32toh(be_v);
    return 0;
}

int read_u64(int fd, uint64_t *v) {
    uint64_t be_v;
    int r = read_perf(fd, &be_v, 8);
    if (r < 0) return -1;
    *v = be64toh(be_v);
    return 0;
}

int write_perf(int fd, const void *buf, size_t count) { // 
    size_t off = 0; // offset
    const uint8_t *p = buf; // buffer

    while (off < count) { // tant qu'on a pas écrit tous les octets
        ssize_t w = write(fd, p + off, count - off); // on écrit a partir de l'offset ce qu'il reste
        if (w < 0) { // si erreur
            if (errno == EINTR) continue; // Gestion des interruptions (EINTR).
            return -1;// arrêt en cas d'échec d'écriture.
        }
        if (w == 0) return -1; // si on a rien écrit c'est une erreur
        off += (size_t)w; // on avance de ce qu'on a écrit
    }
    return 0; 
}

int read_perf(int fd, void *buf, size_t count) {
    size_t off = 0; // offset
    uint8_t *p = buf; // buffer

    while (off < count) { // tant qu'on a pas lu tous les octets
        ssize_t r = read(fd, p + off, count - off); // on lit a partir de l'offset
        if (r < 0) { // si erreur
            if (errno == EINTR) continue; 
            return -1; 
        }
        if (r == 0) return -1; 
        off += (size_t)r;
    }
    return 0;
}

int write_str(int fd, const char *str){
    uint32_t len;
    if (str == NULL) { // si la chaîne est vide (NULL).
        len = 0;
    } else { // calcul de la longueur de la chaîne.
        len = (uint32_t)strlen(str);
    }
    if (write_u32(fd, len) < 0){return -1;} // retour erreur écriture
    if (len == 0) return 0; // Retour immédiat si longueur nulle.
    if (write_perf(fd, str, len) < 0){return -1;} // retour erreur écriture
    return 0; //
}

int read_str(int fd, char **str) {
    uint32_t len;
    if (read_u32(fd, &len) < 0) return -1; // retour erreur écriture
    char *s = malloc((size_t)len + 1); //malloc pour le str
    if (!s) return -1; // si le malloc n'a pas marché err
    if (len > 0) { // Si la taille est supérieure à 0.
        if (read_perf(fd, s, len) < 0) { free(s); return -1; } // retour erreur lecture
    }
    s[len] = '\0'; // 0 en dernier elem
    *str = s; // on fait pointer str sur s
    return 0;
}


// Gestion des entiers signés selon le protocole.
int write_i64(int fd, int64_t v) { 
    return write_u64(fd, (uint64_t)v); // on écrit juste en le convertissant en uint64_t
}

int read_i64(int fd, int64_t *v) {
    uint64_t u;
    if (read_u64(fd, &u) < 0) return -1; // retour erreur lecture
    *v = (int64_t)u; // cast
    return 0;
}






