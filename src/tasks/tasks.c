#include "tasks.h"
#include "readwrite.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <time.h>

void freeTask (task *task ){
    if (!task)
    {
        return;
    }
    if (task->task_id)
    {
        free(task->task_id);
    }
    if (task-> task_name)
    {
        free(task-> task_name);
    }
    if (task-> argv)
    {
        for (uint32_t i = 0; i < task -> argc; i++)
        {
            if (task->argv[i])
            {           
                free(task-> argv[i]);
            }
        }
        free (task ->argv);
    }
    if (task->soustasks)
    {
        for (int i = 0; i <task->nb_soustasks; i++)
        {
            if (task->soustasks[i])
            {
                freeTask(task->soustasks[i]);
            }
        }
        free (task->soustasks);
    }
    free(task);
    
}

int comparer_dir(const void *a, const void *b){
    const char **dir_a = (const char **)a;
    const char **dir_b = (const char **)b;
    return strcmp(*dir_a, *dir_b);
}


char **chercheargv(const char *task_name, uint32_t *argc)  {
    int fd = open(task_name, O_RDONLY);
    if(fd < 0){
        perror("Erreur de lecture");
        return NULL;
    }

    uint32_t compteur = read_uint32(fd); // on lit les 4 premiers octets de de la tache (nombre d'arguments)
    *argc =compteur; // nb d'args

    char **argv = calloc(compteur + 1, sizeof(char*));  // +1 pour le NULL final
    if (!argv) // si argv n'a pas pu être alloué
    {
        perror("probleme d'allocation");
        close(fd);
        return NULL;
    }
     for(uint32_t i = 0; i < compteur; i++){ // pr chaque argument
        uint32_t len = read_uint32(fd); // on lit sa taille
        argv[i] = calloc(1, len + 1); // on alloue sa mem
        if (!argv[i]) 
        {
            perror("probleme d'allocation");
            close(fd);
            for (uint32_t j = 0; j < i; j++)
            {
                free(argv[j]);
            }
            free(argv);
            return NULL;
        }
        
        read(fd, argv[i], len); // on le met dans argv
    }
    close(fd);
    return argv;
}

task *opentask(char *dirname, const char *id) {
    task *t = calloc(1, sizeof(task)); // créer une nouvelle struct task
    if (!t)
    {
        return NULL;
    }
    t->task_id  = strdup(id); // on alloc id dans la memooire et task id pointe dessus
    if (!t->task_id)
    {
        freeTask(t);
        return NULL;
    }
    
    char path[MAX_PS];
    snprintf(path, sizeof(path), "%s/%s", dirname, id); //Donc dans le buffer path, on écrit le path en entier
    t->task_name = strdup(path); // task_name pointe vers le path
    if (!t->task_name)
    {
        freeTask(t);
        return NULL;
    }

    char timings[MAX_PS]; 
    snprintf(timings, sizeof(timings), "%s/timing", path); //on écrit le path de timings dans le buf
    int fd = open(timings, O_RDONLY); 
    if(fd >= 0) {
        t->minutes = read_uint64(fd);
        t->heure = read_uint32(fd);
        read(fd, &t->jour, 1);
        close(fd);
    }

    struct stat st;
    char cmd[MAX_PS];
    snprintf(cmd, sizeof(cmd), "%s/cmd", path);
    int has_cmd = (stat(cmd, &st) == 0 && S_ISDIR(st.st_mode));
    char type_path[MAX_PS];
    char argv_path[MAX_PS];
    const char *ascmd = NULL;

     if (has_cmd) { //SQ
        snprintf(type_path, sizeof(type_path), "%s/type", cmd);
        snprintf(argv_path, sizeof(argv_path), "%s/argv", cmd);
        ascmd = cmd;          // sous tasks SQ dans le cmd
    } else {
        // Cas sous-tâche interne (0, 1, 2, 1/0, 1/1, etc.)
        snprintf(type_path, sizeof(type_path), "%s/type", path);
        snprintf(argv_path, sizeof(argv_path), "%s/argv", path);
        ascmd = path;             // pas de cmd dans les SI
    }
    
    fd = open(type_path, O_RDONLY); // ouvrir le fichier type
    if(fd<0){ 
        perror("Erreur dans l'ajout de la tâche, type non défini");
        freeTask(t);
        return NULL;
    } else {
        t->type = read_uint16(fd);  // on read les 2 octets
    }
    close(fd); 

    if(t->type == SI){
        t->argv = chercheargv(argv_path, &t->argc);
        if (!t->argv)
        {
            perror("erreur d'allocation");
            freeTask(t);
            return NULL ;
        }
    } else if (t->type == SQ) {
        DIR *d = opendir(ascmd); // ouvrir le dossier cmd
        if (!d) {
            perror("opendir");
            freeTask(t); 
            return NULL;
        }
        struct dirent *ent;
        t->soustasks = NULL;
        char **dir_names = NULL;
        t->nb_soustasks = 0;
        int n = 0;
        while ((ent = readdir(d))) {
            if(ent->d_name[0] == '.')continue;
            struct stat st;
            char chemincomp[MAX_PS];
            snprintf(chemincomp, sizeof(chemincomp), "%s/%s", ascmd, ent->d_name);
            if (stat(chemincomp, &st) == -1 || (!S_ISDIR(st.st_mode))) continue; 

            char *copy = strdup(ent->d_name);
            if (!copy) continue;

            dir_names = realloc(dir_names, (n+1)*sizeof(char*));
            if(!dir_names){
                perror("realloc");
                free(copy);
                closedir(d);
                return NULL;

            }
            dir_names[n++] = copy;
        }
    closedir(d);

    if(n>0){
        qsort(dir_names, n, sizeof(char*), comparer_dir);
    }

    t->soustasks = calloc(n, sizeof(task*));
    t->nb_soustasks = n;
    for(int i = 0;i<n;i++){
        task *sub = opentask(ascmd, dir_names[i]); // on ouvre la sous tache
        free(dir_names[i]);
        if (!sub) { //pareil pour sub
                perror("erreur sous-tâche");
                freeTask(t);     // libère t et toutes les sous-tâches précédentes
                closedir(d);
                return NULL;
            }
            t->soustasks[i] = sub; // on ajoute la sous tache au tableau
        }
        free(dir_names);

        }

    return t;
}

int checktime (task *task){
    time_t actuel = time(NULL);
    struct tm *tm =localtime(&actuel);
    if (!((task->minutes >> tm->tm_min)&1))
    {
        return 0;
    }

    if (!((task->heure >> tm->tm_hour)&1))
    {
        return 0;
    }

    if (!((task->jour >> tm->tm_wday)&1))
    {
        return 0;
    }
    
    return 1;
}

int count_tasks(const char *tasks_dir) {
    DIR *d = opendir(tasks_dir);
    if (!d) {
        perror("opendir tasks");
        return -1;
    }

    int count = 0;
    struct dirent *ent;
    struct stat st;
    char path[MAX_PS];

    while ((ent = readdir(d))) {
        if (ent->d_name[0] == '.')
            continue;

        snprintf(path, sizeof(path), "%s/%s", tasks_dir, ent->d_name);
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            count++;
        }
    }

    closedir(d);
    return count;
}




