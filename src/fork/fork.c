#include "fork.h"
#include "tasks.h"
#include "readwrite.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <dirent.h>
#include "signals.h"

int execTask(task *task){
    if (!task)
    {
        return 0;
    }

    if (task -> type == SI)
    {
        char out[MAX_PS], err[MAX_PS] , time_exit[MAX_PS];
        snprintf(out, sizeof(out), "%s/stdout", task->task_name);
        snprintf(err, sizeof(err), "%s/stderr", task->task_name);
        snprintf(time_exit, sizeof(time_exit), "%s/times-exitcodes", task->task_name);
        pid_t pid = fork();
        if (pid == 0)
        {
            int fd_out = open(out ,O_WRONLY|O_CREAT|O_TRUNC,0777);
            int fd_err = open(err,O_WRONLY|O_CREAT|O_TRUNC,0777);

            if(fd_out < 0 || fd_err < 0){
                perror("ouverture fdout fderr");
                exit(1);
            }
            dup2(fd_out,STDOUT_FILENO);
            dup2(fd_err,STDERR_FILENO);

            close(fd_out);
            close(fd_err);

            execvp(task->argv[0], task->argv);
            perror("erreur execvp");
			exit(1);
        }
        int status;
        while (waitpid(pid, &status, 0) == -1 && errno == EINTR);
        int status_exit;
        if (WIFEXITED(status))
        {
            status_exit = WEXITSTATUS(status);
        }else {
            status_exit= -1;
        }
        write_times_exitcodes(time_exit, status_exit);
        return status_exit;
    }
    
     else if (task->type == SQ) {
        int last_exit_code = 0;

        char out[MAX_PS], err[MAX_PS] , time_exit[MAX_PS];
        snprintf(out, sizeof(out), "%s/stdout", task->task_name);
        snprintf(err, sizeof(err), "%s/stderr", task->task_name);
        snprintf(time_exit, sizeof(time_exit), "%s/times-exitcodes", task->task_name);


        int fd_out = open(out ,O_WRONLY|O_CREAT|O_TRUNC,0777);
        int fd_err = open(err,O_WRONLY|O_CREAT|O_TRUNC,0777);
            if(fd_out < 0 || fd_err < 0){
                perror("ouverture fdout fderr");
                exit(1);
            }
    // 1) Exécuter les sous-tâches
    for (int i = 0; i < task->nb_soustasks; i++) {
        last_exit_code =execTask(task->soustasks[i]);
        char stdout_enfant[MAX_PS];
        snprintf(stdout_enfant, sizeof(stdout_enfant), "%s/stdout", task->soustasks[i]->task_name);
        char stderr_enfant[MAX_PS];
        snprintf(stderr_enfant, sizeof(stderr_enfant), "%s/stderr", task->soustasks[i]->task_name);

            stdconcat(stdout_enfant, fd_out);
            stdconcat(stderr_enfant, fd_err);

    }

    close(fd_out);
    close(fd_err);

    // 2) Enregistrer l'exécution de la tâche SQ elle-même
    write_times_exitcodes(time_exit, last_exit_code);
    return last_exit_code;

    }
    return 0;
}



void run_principal(const char *root_dir){ //root_dir = /tmp/user/erraid  (aussi on a fork ici)
    
    char task_dir[MAX_PS]; // chemin du dossier des tâches
    snprintf(task_dir, sizeof(task_dir), "%s/tasks", root_dir); // créer le chemin du dossier des tâches
    DIR *d = opendir(task_dir); // ouvrir le dossier des tâches
    if(!d){
        perror("impossible d'ouvrir task_dir");
        return;
    }
    struct dirent *ent; 
    while ((ent=readdir(d))){ // pour chaque entrée dans le dossier
        if (ent->d_name[0]=='.') continue;
        if (ent->d_type != DT_DIR) continue;
        task *t=opentask(task_dir, ent->d_name); 
        //printf("Tâche %s ouverte.\n", ent->d_name);
         if (!t)continue;
        if (checktime(t)){
            pid_t pid = fork();//création d'un processus fils pour chaque task
            if (pid == 0){ 
                reset_child_signals();
                execTask(t);
                freeTask(t);
                closedir(d);
                exit(0);
            } 
        }
        freeTask(t);
    }
    closedir(d);
}
