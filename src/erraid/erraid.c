#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include "fork.h"
#include "tasks.h"
#include "signals.h"
#include "types.h"
#include "pipereadwrite.h"
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <endian.h>
#include <inttypes.h>

static int reply_file(int fd2, const char *path) { // Renvoie OK ou ER en cas d'erreur.
    int f = open(path, O_RDONLY); //ça doit lire le fichier
    if (f < 0) { write_u16(fd2, ER); write_u16(fd2, NR); return -1; }

    struct stat st;
    if (fstat(f, &st) < 0) { close(f); write_u16(fd2, ER); write_u16(fd2, NR); return -1; }

    uint32_t n = (uint32_t)st.st_size;
    char *buf = malloc(n ? n : 1);
    if (!buf) { close(f); write_u16(fd2, ER); write_u16(fd2, NR); return -1; }

    ssize_t r = 0;
    if (n) r = read(f, buf, n);
    close(f);
    if (n && r != (ssize_t)n) { free(buf); write_u16(fd2, ER); write_u16(fd2, NR); return -1; }

    write_u16(fd2, OK);//Succès : envoi du signal OK.
    write_u32(fd2, n);
    if (n) write(fd2, buf, n);

    free(buf);
    return 0;
}

static void serialtask(int fd2, task *t) { //Nous permets de récupérer les argc et argv
    write_u16(fd2, t->type); // On envoie le type

    if (t->type == SI) {
        write_u32(fd2, t->argc);
        for (uint32_t i = 0; i < t->argc; i++) {
            write_str(fd2, t->argv[i]);
        }
    } 
    else { 
        // On envoie le nombre de sous-tâches
        write_u32(fd2, (uint32_t)t->nb_soustasks);
        
        // Et on réapplique la fonction pour chacune
        for (int i = 0; i < t->nb_soustasks; i++) {
            serialtask(fd2, t->soustasks[i]);
        }
    }
}

int pipes_create(const char *chemin_fin){  // 
    char pipes[MAX_PS]; 
    char pipes_request[MAX_PS]; 
    char pipes_reply[MAX_PS];
    
    snprintf(pipes, sizeof(pipes), "%s/pipes", chemin_fin); 
    snprintf(pipes_request, sizeof(pipes_request), "%s/erraid-request-pipe", pipes);
    snprintf(pipes_reply, sizeof(pipes_reply), "%s/erraid-reply-pipe", pipes);

    if (mkdir(pipes, 0777) < 0 && errno != EEXIST) {
        perror("mkdir pipes");
        return -1;
    }
    if (mkfifo(pipes_request, 0777) < 0 && errno != EEXIST) {
        perror("mkfifo request");
        return -1;
    }
    if (mkfifo(pipes_reply, 0777) < 0 && errno != EEXIST) {
        perror("mkfifo reply");
        return -1;
    }
    return 0; 
}

int rm_rec(const char *path) { //Suppression récursive du répertoire et de son contenu.
    DIR *d = opendir(path);
    struct dirent *ent;
    char chemin_fin[MAX_PS];
    struct stat info;

    if (!d){
        perror("impossible d'ouvrir task_dir");
        return -1;
    }

    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 ||
            strcmp(ent->d_name, "..") == 0)
            continue;

        snprintf(chemin_fin, sizeof(chemin_fin),
                 "%s/%s", path, ent->d_name);

        stat(chemin_fin, &info);

        if (S_ISDIR(info.st_mode)) {
            rm_rec(chemin_fin);
        } else {
            unlink(chemin_fin);
        }
    }

    closedir(d);
    rmdir(path);
    return 0;
}


static int comp(const void *a, const void *b) {
    uint64_t x = *(const uint64_t*)a;
    uint64_t y = *(const uint64_t*)b;
    return (x < y) - (x > y); // ordre decroissant
}



//Optimisation : utilisation d'uint au lieu de chaînes.
void pipes_read(const char *request_path,const char *reply_path, const char *task_path){
    int failed =0;
    uint16_t cmd;
    int fd = open(request_path, O_RDONLY); // on open seulement le pipe en lect
    if (fd < 0) return;
    if (read_u16(fd, &cmd) < 0) { 
        close(fd); 
        return; 
    }

    int fd2 = -1; // Le pipe de réponse est fermé par défaut.

    // Ouverture du pipe reply différée pour éviter les interblocages (deadlocks).
    if (cmd == LS || cmd == TX || cmd == SO || cmd == SE || cmd == CB || cmd == CR || cmd == RM || cmd == TM){
        fd2 = open(reply_path, O_WRONLY); // Ouverture du pipe en écriture seule (O_WRONLY).
        if (fd2 < 0) { 
            close(fd); 
            return; 
        }
    }

    switch (cmd) {

    case LS: {
        DIR *d = opendir(task_path);
        if (!d) {
            write_u16(fd2, OK);
            write_u32(fd2, 0);
            break;
        }

        // collecter les ids des tâches
        uint64_t *ids = NULL;
        size_t n = 0;
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            char full[MAX_PS];
            struct stat st;
            snprintf(full, sizeof(full), "%s/%s", task_path, ent->d_name);
            if (stat(full, &st) < 0 || !S_ISDIR(st.st_mode)) continue;

            uint64_t id = strtoull(ent->d_name, NULL, 10);
            uint64_t *tmp = realloc(ids, (n + 1) * sizeof(uint64_t)); //Réallocation mémoire pour chaque nouvelle tâche.
            if (!tmp) { free(ids); ids = NULL; n = 0; break; }
            ids = tmp;
            ids[n++] = id;
        }
        closedir(d);

        // Tri des IDs de tâches par ordre décroissant.
        qsort(ids, n, sizeof(uint64_t), comp);

        uint64_t *valid_ids = (n > 0) ? malloc(n * sizeof(uint64_t)) : NULL; 
        task **loaded_tasks = (n > 0) ? malloc(n * sizeof(task*)) : NULL;

        //Gestion des cas d'erreur d'allocation mémoire.
        if (n > 0 && (!valid_ids || !loaded_tasks)) {
            free(ids);
            if(valid_ids) free(valid_ids);
            if(loaded_tasks) free(loaded_tasks);
            if (fd2 >= 0) { write_u16(fd2, ER); write_u16(fd2, NR); }
            break;
        }

        size_t m = 0;
        for (size_t i = 0; i < n; i++) {
            char idstr[32];
            snprintf(idstr, sizeof(idstr), "%" PRIu64, ids[i]);
            task *t = opentask(task_path, idstr); // On ouvre 1 seule fois
            if (t) {
                valid_ids[m] = ids[i];
                loaded_tasks[m] = t;
                m++;
            }
        }

        // enfin OK
        write_u16(fd2, OK);
        write_u32(fd2, (uint32_t)m);

        for (size_t i = 0; i < m; i++) {
            task *t = loaded_tasks[i];
            write_u64(fd2, valid_ids[i]);
            write_u64(fd2, t->minutes);
            write_u32(fd2, t->heure);
            write_u8(fd2, t->jour);
            write_u16(fd2, t->type);

            if (t->type == SI) {
                write_u32(fd2, t->argc);
                for (uint32_t a = 0; a < t->argc; a++) write_str(fd2, t->argv[a]);
            } else {
                write_u32(fd2, (uint32_t)t->nb_soustasks);
                for (int s = 0; s < t->nb_soustasks; s++) serialtask(fd2, t->soustasks[s]);
            }
            freeTask(t); // Libération de la mémoire allouée pour la structure de tâche.
        }

        free(valid_ids);
        free(loaded_tasks);
        free(ids);
        break;
    }

    case RM: {
        uint64_t id;
        if (read_u64(fd, &id) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        char task_del[MAX_PS];
        snprintf(task_del, sizeof(task_del), "%s/%" PRIu64, task_path, id);

        if (access(task_del, F_OK) != 0) {   // dossier inexistant
            write_u16(fd2, ER);
            write_u16(fd2, NF);
            break;
        }

        if (rm_rec(task_del) < 0) {
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }

        write_u16(fd2, OK);
        break;
    }

    case TM: {
            stop = 1;
            write_u16(fd2, OK);
            kill(getppid(), SIGTERM); 
            break;
        }

    case SO: {
    uint64_t id;
    if (read_u64(fd, &id) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

    char taskdir[MAX_PS];
    snprintf(taskdir, sizeof(taskdir), "%s/%" PRIu64, task_path, id);

    struct stat st;
    if (stat(taskdir, &st) < 0 || !S_ISDIR(st.st_mode)) {
        write_u16(fd2, ER); write_u16(fd2, NF);
        break;
    }

    char filepath[MAX_PS];
    snprintf(filepath, sizeof(filepath), "%s/stdout", taskdir);

    if (reply_file(fd2, filepath) < 0) { /* reply_file a déjà géré l'erreur */ }
    break;
}


    case SE: {
    uint64_t id;
    if (read_u64(fd, &id) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

    char taskdir[MAX_PS];
    snprintf(taskdir, sizeof(taskdir), "%s/%" PRIu64, task_path, id);

    struct stat st;
    if (stat(taskdir, &st) < 0 || !S_ISDIR(st.st_mode)) {
        write_u16(fd2, ER); write_u16(fd2, NF);
        break;
    }

    char filepath[MAX_PS];
    snprintf(filepath, sizeof(filepath), "%s/stderr", taskdir);

    if (reply_file(fd2, filepath) < 0) { /* déjà répondu */ }
    break;
}

    case TX: {
        uint64_t id;
        if (read_u64(fd, &id) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        char hist_path[MAX_PS];
        snprintf(hist_path, sizeof(hist_path), "%s/%" PRIu64 "/times-exitcodes", task_path, id);

        int fd_hist = open(hist_path, O_RDONLY);
        if (fd_hist < 0) {
            write_u16(fd2, ER); 
            write_u16(fd2, NF);
            break;
        }

        struct stat st;
        if (fstat(fd_hist, &st) < 0) { 
        close(fd_hist); 
        write_u16(fd2, ER); 
        write_u16(fd2, NF); 
        break; 
        }

        uint32_t entrees = (uint32_t)(st.st_size /10); // Calcul du nombre d'enregistrements (10 octets par entrée).

        write_u16(fd2, OK); // Confirmation de succès.
        write_u32(fd2, entrees); // avec le nb d'entrees

        int failed_tx = 0;

        for (uint32_t k = 0; k < entrees; k++) {
            uint64_t be_ts;
            uint16_t be_code;

            if (read_u64(fd_hist, &be_ts) < 0) { failed_tx = 1; break; }
            if (read_u16(fd_hist, &be_code) < 0) { failed_tx = 1; break; }

            write_u64(fd2, be_ts);
            write_u16(fd2, be_code);
        }

        if (failed_tx) {
            close(fd_hist);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }

        close(fd_hist);
        break;
    }
    case CR: {
        //Récupération des timings de notre tâche
        uint64_t minutes; 
        if (read_u64(fd, &minutes) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        uint32_t hours;   
        if (read_u32(fd, &hours) < 0)   { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        uint8_t  days;         
        if (read_u8(fd, &days) < 0)     { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        //Le nombre d'arguments envoyés
        uint32_t argc;
        if (read_u32(fd, &argc) < 0)    { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        char **temp_argv = malloc(sizeof(char*) * argc); //tableaux de commandes envoyées
        if (!temp_argv) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        int failed = 0;
        for (uint32_t k = 0; k < argc; k++) {
            if (read_str(fd, &temp_argv[k]) < 0) {
                for (uint32_t i = 0; i < k; i++) free(temp_argv[i]);
                free(temp_argv);
                write_u16(fd2, ER);
                write_u16(fd2, NR);
                failed = 1;
                break;
            }
        }
        if (failed) break;

        uint64_t new_id = 0; //Nouvelle id de la tâche
        char task_dir[MAX_PS];
        while (1) { //Boucle pour trouver l'ID le plus petit disponible
            snprintf(task_dir, sizeof(task_dir), "%s/%lu", task_path, new_id);
            if (access(task_dir, F_OK) != 0) break; 
            new_id++;
        }

        //Processus de création de la tâche et son arborescence
        if (mkdir(task_dir, 0777) < 0) {
            perror("mkdir task");
            for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
            free(temp_argv);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }

        char cmd_dir[MAX_PS];
        snprintf(cmd_dir, sizeof(cmd_dir), "%s/cmd", task_dir);
        if (mkdir(cmd_dir, 0777) < 0) {
            perror("mkdir cmd");
            for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
            free(temp_argv);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }

        char path_timing[MAX_PS];
        snprintf(path_timing, sizeof(path_timing), "%s/timing", task_dir);
        int fd_t = open(path_timing, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd_t < 0) {
            for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
            free(temp_argv);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }
        uint64_t min_be = htobe64(minutes);
        uint32_t hour_be = htobe32(hours);
        write(fd_t, &min_be, 8);
        write(fd_t, &hour_be, 4);
        write(fd_t, &days, 1);
        close(fd_t);

        char path_type[MAX_PS];
        snprintf(path_type, sizeof(path_type), "%s/type", cmd_dir); 
        int fd_type = open(path_type, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd_type < 0) {
            for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
            free(temp_argv);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }
        uint16_t type_val = htobe16(SI); 
        write(fd_type, &type_val, 2);
        close(fd_type);

        char path_argv[MAX_PS];
        snprintf(path_argv, sizeof(path_argv), "%s/argv", cmd_dir);
        int fd_argv = open(path_argv, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd_argv < 0) {
            for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
            free(temp_argv);
            write_u16(fd2, ER);
            write_u16(fd2, NR);
            break;
        }
        uint32_t argc_be = htobe32(argc);
        write(fd_argv, &argc_be, 4);
        for (uint32_t k = 0; k < argc; k++) {
            uint32_t len = strlen(temp_argv[k]);
            uint32_t len_be = htobe32(len);
            write(fd_argv, &len_be, 4);
            write(fd_argv, temp_argv[k], len);
        }
        close(fd_argv);

        for(uint32_t k=0; k<argc; k++) free(temp_argv[k]);
        free(temp_argv);
        write_u16(fd2, OK);
        write_u64(fd2, new_id);
        break;
    }
    case CB: {
        failed = 0;

        uint64_t min;  if (read_u64(fd, &min) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }
        uint32_t hour; if (read_u32(fd, &hour) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }
        uint8_t  day;  if (read_u8(fd, &day) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        uint16_t type;
        if (read_u16(fd, &type) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        uint32_t nb_tasks;
        if (read_u32(fd, &nb_tasks) < 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        uint64_t *tasks_merged = malloc(sizeof(uint64_t) * nb_tasks);
        if (!tasks_merged && nb_tasks != 0) { write_u16(fd2, ER); write_u16(fd2, NR); break; }

        for (uint32_t k = 0; k < nb_tasks; k++) {
            if (read_u64(fd, &tasks_merged[k]) < 0) { failed = 1; }
        }
        if (failed) {
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }

        // ID validé.
        uint64_t new_id = 0;
        char task_dir[MAX_PS];
        while (1) {
            snprintf(task_dir, sizeof(task_dir), "%s/%" PRIu64, task_path, new_id);
            if (access(task_dir, F_OK) != 0) break;
            new_id++;
        }

        if (mkdir(task_dir, 0777) < 0) {
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }

        char cmd_dir[MAX_PS];
        snprintf(cmd_dir, sizeof(cmd_dir), "%s/cmd", task_dir);
        if (mkdir(cmd_dir, 0777) < 0) {
            rm_rec(task_dir);
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }

        // timing
        char path_timing[MAX_PS];
        snprintf(path_timing, sizeof(path_timing), "%s/timing", task_dir);
        int fd_t = open(path_timing, O_WRONLY|O_CREAT|O_TRUNC, 0666);
        if (fd_t < 0) {
            rm_rec(task_dir);
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }
        uint64_t m_be = htobe64(min);
        uint32_t h_be = htobe32(hour);
        write(fd_t, &m_be, 8);
        write(fd_t, &h_be, 4);
        write(fd_t, &day, 1);
        close(fd_t);

        // reset history
        char path_hist[MAX_PS];
        snprintf(path_hist, sizeof(path_hist), "%s/times-exitcodes", task_dir);
        int fd_hist0 = open(path_hist, O_WRONLY|O_CREAT|O_TRUNC, 0666);
        if (fd_hist0 < 0) {
            rm_rec(task_dir);
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }
        close(fd_hist0);

        // cmd/type
        char path_type[MAX_PS];
        snprintf(path_type, sizeof(path_type), "%s/type", cmd_dir);
        int fd_type = open(path_type, O_WRONLY|O_CREAT|O_TRUNC, 0666);
        if (fd_type < 0) {
            rm_rec(task_dir);
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NR);
            break;
        }
        uint16_t be = htobe16(type);
        write(fd_type, &be, 2);
        close(fd_type);

        //boucles pour du coup supprimer l'ancienne arborescence des tasks fusionnées, concept que nous avons du modifier 

        for (uint32_t k = 0; k < nb_tasks; k++) {
            char old_task_dir[MAX_PS];
            char old_cmd_path[MAX_PS];
            struct stat st;

            snprintf(old_task_dir, sizeof(old_task_dir), "%s/%" PRIu64, task_path, (uint64_t)tasks_merged[k]);
            snprintf(old_cmd_path, sizeof(old_cmd_path), "%s/cmd", old_task_dir);

            if (stat(old_task_dir, &st) < 0 || !S_ISDIR(st.st_mode)) { failed = 1; break; }
            if (stat(old_cmd_path, &st) < 0 || !S_ISDIR(st.st_mode)) { failed = 1; break; }
        }

        if (failed) {
            rm_rec(task_dir);
            free(tasks_merged);
            write_u16(fd2, ER); write_u16(fd2, NF);  // NF est plus logique ici
            break;
        }


        for (uint32_t k = 0; k < nb_tasks; k++) {
            char old_task_dir[MAX_PS];
            char old_cmd_path[MAX_PS];
            char new_task_path[MAX_PS];

            snprintf(old_task_dir, sizeof(old_task_dir), "%s/%" PRIu64, task_path, (uint64_t)tasks_merged[k]);
            snprintf(old_cmd_path, sizeof(old_cmd_path), "%s/cmd", old_task_dir);
            snprintf(new_task_path, sizeof(new_task_path), "%s/%u", cmd_dir, k);

            if (rename(old_cmd_path, new_task_path) < 0) { failed = 1; break; }
            rm_rec(old_task_dir);
        }

        free(tasks_merged);

        if (failed) {
            write_u16(fd2, ER); write_u16(fd2, NR);
        } else {
            write_u16(fd2, OK); write_u64(fd2, new_id);
        }
        break;
    }

    }

    close(fd);
    if (fd2 >= 0) close(fd2);
} // 


int main(int argc, char **argv){

    const char *default_chemin = "tmp/erraid";
    const char *user = getenv("USER");
    char chemin[MAX_PS];

    if (!user) {
        strncpy(chemin, default_chemin, sizeof(chemin)-1);
        chemin[sizeof(chemin)-1] = '\0';
    } else {
        snprintf(chemin, sizeof(chemin), "/tmp/%s/erraid", user);
    }

    const char *chemin_fin = chemin;
    if (argc == 3 && strcmp(argv[1], "-R") == 0) {
        chemin_fin = argv[2];
    }

    init_signals(); //pour gérer SIGTERM,SIGINT 

    // chemins pipes
    char pipes_dir[MAX_PS];
    char request_path[MAX_PS];
    char reply_path[MAX_PS];
    snprintf(pipes_dir, sizeof(pipes_dir), "%s/pipes", chemin_fin);
    snprintf(request_path, sizeof(request_path), "%s/erraid-request-pipe", pipes_dir);
    snprintf(reply_path, sizeof(reply_path), "%s/erraid-reply-pipe", pipes_dir);

    // chemin tasks
    char task_path[MAX_PS];
    snprintf(task_path, sizeof(task_path), "%s/tasks", chemin_fin);

    // création des pipes
    if (pipes_create(chemin_fin) < 0) {
        perror("pipes_create");
        return 1;
    }
    if (mkdir(task_path, 0777) < 0 && errno != EEXIST) {
        perror("mkdir tasks");
        return 1;
    }

    // pour le fork, l'enfant s'occupe des serveur pipes, le parent, quant à lui, s'occupe de la boucle chaque minute
    pid_t server_pid = fork();
    if (server_pid < 0) {
        perror("fork");
        return 1;
    }

    if (server_pid == 0) { //boucle serveur pipes
        while (!stop) {
            pipes_read(request_path, reply_path, task_path);
        }
        _exit(0);
    }

    // boucle minute
    time_t last_run_minute = 0;
    time_t now = time(NULL);
    int attente = 60 - (now % 60);
    if (attente <= 0) attente = 60;
    while (!stop && (attente = sleep(attente)) > 0) {}
    while (!stop) {
        now = time(NULL);
        time_t cur_min = now / 60;
        if (cur_min > last_run_minute) {
            run_principal(chemin_fin);
            last_run_minute = cur_min;
        }
        attente = 60 - (now % 60);
        if (attente <= 0) attente = 60;
        while (!stop && (attente = sleep(attente)) > 0) {}
    }
    // Arrêt forcé du processus serveur enfant.
    kill(server_pid, SIGTERM);
    waitpid(server_pid, NULL, 0);
    return 0;

}