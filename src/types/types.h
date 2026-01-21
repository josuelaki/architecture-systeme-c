#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>

#define MAX_PS 512
#define SI 0x5349
#define SQ 0x5351
#define LS 0x4c53
#define CR 0x4352 
#define CB 0x4342 
#define RM 0x524d
#define TX 0x5458 
#define SO 0x534f 
#define SE 0x5345
#define TM 0x4b49
#define OK 0x4f4b
#define ER 0x4552
#define NF 0x4e46
#define NR 0x4e52
#define PL 0x504c
#define IF 0x4946

typedef struct task {
    char *task_id; // nom de la tâche 
    char *task_name; //path de la tâche
    uint16_t type; //(SI ou SQ)
    char **argv; //arguments de la tâche
    //dates en uint
    uint64_t minutes;
    uint32_t heure;
    uint8_t jour; 

    struct task **soustasks; // tab de pointeurs vers les sous-tâches
    int nb_soustasks; // nombre de sous-tâches

    uint32_t argc; //argv.length

} task;

#endif