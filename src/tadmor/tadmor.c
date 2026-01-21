#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <sys/wait.h>
#include "pipereadwrite.h"
#include "types.h"
#include "readwrite.h"
#include <time.h>
#include <inttypes.h>

void afficher_term(uint64_t val, int max_bits) { //affichage tmp 
    uint64_t complet = (max_bits == 64) ? ~0ULL : ((1ULL << max_bits) - 1);
    if ((val & complet) == complet) {
        printf("*");
        return;
    }

    int first = 1;
    int i = 0;
    while (i < max_bits) {
        if (((val >> i) & 1ULL) == 0) { i++; continue; }

        int start = i;
        int end = i;
        while (end + 1 < max_bits && ((val >> (end + 1)) & 1ULL)) end++;

        if (!first) printf(",");
        if (start == end) printf("%d", start);
        else printf("%d-%d", start, end);

        first = 0;
        i = end + 1;
    }
}

int afficher_tache(int fd, uint16_t type) { // Affichage détaillé de la tâche et de ses arguments.
    if (type == SI) {
        uint32_t nb_args;
        if (read_u32(fd, &nb_args) < 0) return -1;
        
        for (uint32_t i = 0; i < nb_args; i++) {
            char *s = NULL;
            if (read_str(fd, &s) < 0) { 
                if(s) free(s); 
                return -1; 
            }
            printf("%s%s", (i==0 ? "" : " "), s ? s : "");
            free(s);
        }
    } else { 
        uint32_t nb_sous;
        if (read_u32(fd, &nb_sous) < 0) return -1;
        
        const char *sep = " ; ";
        if (type == PL) { printf("PIPE( "); sep = " | "; }
        else if (type == IF) { printf("IF( "); sep = " ELSE "; }
        else printf("( "); 

        for (uint32_t i = 0; i < nb_sous; i++) {
            if (i > 0) printf("%s", sep);
            uint16_t type_enfant;
            if (read_u16(fd, &type_enfant) < 0) return -1;
            
            if (afficher_tache(fd, type_enfant) < 0) return -1;
        }
        printf(" )");
    }
    return 0;
}


int main(int argc, char **argv){

char pipesdir[MAX_PS];
char pipe_fin[MAX_PS];
char pipe_reply[MAX_PS];
const char *user = getenv("USER");
snprintf(pipesdir, sizeof(pipesdir), "/tmp/%s/erraid/pipes", user ? user : "");

const char *arg_p = NULL;
const char *arg_r = NULL;
//Détermination du répertoire des pipes.
// scan de TOUTES les options, sans break
for (int j = 1; j + 1 < argc; j++) {
  if (strcmp(argv[j], "-P") == 0) arg_p = argv[j + 1];
  else if (strcmp(argv[j], "-R") == 0) arg_r = argv[j + 1];
}

// priorité à -p
if (arg_p) {
  strncpy(pipesdir, arg_p, sizeof(pipesdir) - 1);
  pipesdir[sizeof(pipesdir) - 1] = '\0';
} else if (arg_r) {
  size_t L = strlen(arg_r);
  if (L >= 6 && strcmp(arg_r + L - 6, "/pipes") == 0) {
    snprintf(pipesdir, sizeof(pipesdir), "%s", arg_r);          // déjà /pipes
  } else {
    snprintf(pipesdir, sizeof(pipesdir), "%s/pipes", arg_r);    // run_dir vers run_dir/pipes
  }
}

snprintf(pipe_fin, sizeof(pipe_fin), "%s/erraid-request-pipe", pipesdir);
snprintf(pipe_reply, sizeof(pipe_reply), "%s/erraid-reply-pipe", pipesdir);

  for (int i = 1; i < argc; i++) { // la boucle qui permet de vérifier chacun des arguments donnés
    if ((strcmp(argv[i], "-P") == 0 || strcmp(argv[i], "-R") == 0) && i + 1 < argc) { 
      i++; 
      continue;
    } else if (strcmp(argv[i], "-l") == 0) {
      int fd = open(pipe_fin, O_WRONLY);
      if (fd < 0) { perror("-l open req"); return 1; }

      if (write_u16(fd, LS) < 0) {
        perror("write LS");
        close(fd);
        return 1;
      }
    close(fd);

    int fd2 = open(pipe_reply, O_RDONLY);
    if (fd2 < 0) { perror("-l open reply"); return 1; }

    uint16_t etat;
    if (read_u16(fd2, &etat) < 0) {
      perror("ls read etat");
      close(fd2);
      return 1;
    }

    if (etat == ER) {
      uint16_t err;
      read_u16(fd2, &err);   // NF/NR...
      close(fd2);
      return 1;
    }

    uint32_t nb; // nombre de tâches reçues
    if (read_u32(fd2, &nb) < 0) {
      perror("ls read nb");
      close(fd2);
      return 1;
    }

    for (uint32_t k = 0; k < nb; k++) { //boucle qui va récupérer les infos de chaque tâches
      uint64_t id, minutes;
      uint32_t heure;
      uint8_t jour;
      uint16_t type;

      if (read_u64(fd2, &id) < 0) { close(fd2); return 1; }
      if (read_u64(fd2, &minutes) < 0) { close(fd2); return 1; }
      if (read_u32(fd2, &heure) < 0) { close(fd2); return 1; }
      if (read_u8(fd2, &jour) < 0) { close(fd2); return 1; }
      if (read_u16(fd2, &type) < 0) { close(fd2); return 1; }

      // On print l'ID en premier
      printf("%" PRIu64 ": ", (uint64_t)id);

      if (minutes == 0 && heure == 0 && jour == 0) {
        // tâche abstraite
        printf("- - - ");
      } else {
        afficher_term(minutes, 60); 
        printf(" ");
        afficher_term(heure, 24);   
        printf(" ");
        afficher_term(jour, 7);      
        printf(" ");
      }

      // Ici on va simplement venir afficher toutes les tâches
      if (afficher_tache(fd2, type) < 0) {
        close(fd2);
        return 1;
      }

      printf("\n");
    }

    close(fd2);
    return 0;

  } else if (strcmp(argv[i], "-c") == 0) { //fonction qui permet de créer des tâches
    int fd = open(pipe_fin, O_WRONLY);
    if (fd < 0) { perror("-c open req"); exit(1); }

    uint64_t minutes = ~0ULL;
    uint32_t hours   = ~0U;
    uint8_t  days    = (uint8_t)~0U;
    int is_abstract = 0;

    int j = i + 1;

    while (j < argc) {
        if (strcmp(argv[j], "-n") == 0) {
            is_abstract = 1;
            j++;
        } else if (strcmp(argv[j], "-m") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            minutes = uint64_string(argv[j]);
            j++;
        } else if (strcmp(argv[j], "-h") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            hours = uint32_string(argv[j]);
            j++;
        } else if (strcmp(argv[j], "-d") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            days = uint8_string(argv[j]);
            j++;
        } else {
            break;
        }
    }

    // si -n a été spécifié alors c'est qu'on ne veut aucune valeurs de temps
    if (is_abstract) {
        minutes = 0;
        hours   = 0;
        days    = 0;
    }

    if (j >= argc) { close(fd); exit(1); } // il faut une commande

    write_u16(fd, CR);
    write_u64(fd, minutes);
    write_u32(fd, hours);
    write_u8(fd, days);

    int first_command = j;
    uint32_t nb_commands = 0;

    while (j < argc) {
        nb_commands++;
        j++;
    }

    write_u32(fd, nb_commands);
    for (uint32_t k = 0; k < nb_commands; k++) {
        write_str(fd, argv[first_command + k]);
    }
    close(fd);

    int fd2 = open(pipe_reply, O_RDONLY);
if (fd2 < 0) { perror("-c open reply"); return 1; }

uint16_t ans;
if (read_u16(fd2, &ans) < 0) { perror("read ans"); close(fd2); return 1; }

if (ans == ER) {
    uint16_t err;
    if (read_u16(fd2, &err) < 0) { perror("read err"); close(fd2); return 1; }
    close(fd2);
    return 1;
}

// ans == OK : lire l'id créé
uint64_t new_id;
if (read_u64(fd2, &new_id) < 0) { perror("read new_id"); close(fd2); return 1; }

printf("%" PRIu64 "\n", new_id);
close(fd2);

    i = j - 1;
    
    close(fd2);
  } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "-i") == 0) { //Ici nous allons pouvoir combine des tâches, que ce soit en normal, pipeline ou bien conditionnel

    uint16_t type; //Type de la tâche traîtée
    if (strcmp(argv[i], "-s") == 0) { 
      type = SQ;
    } else if (strcmp(argv[i], "-p") == 0) {
      type = PL;
    } else {
      type = IF; 
    }                                  

    int fd = open(pipe_fin, O_WRONLY);
    if (fd < 0) { perror("combine open req"); exit(1); }

    uint64_t minutes = ~0ULL;
    uint32_t hours   = ~0U;
    uint8_t  days    = (uint8_t)~0U;
    int is_abstract = 0;

    int j = i + 1; //j va nous servir pour ne pas avoir à toucher i
    while (j < argc) { //essentiellement la même boucle que create 
        if (strcmp(argv[j], "-n") == 0) {
            is_abstract = 1;
            j++;
        }
        else if (strcmp(argv[j], "-m") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            minutes = uint64_string(argv[j]);
            j++;
        }
        else if (strcmp(argv[j], "-h") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            hours = uint32_string(argv[j]);
            j++;
        }
        else if (strcmp(argv[j], "-d") == 0) {
            j++;
            if (j >= argc) { close(fd); exit(1); }
            days = uint8_string(argv[j]);
            j++;
        }
        else {
            break; 
        }
    }

    if (is_abstract) { minutes = 0; hours = 0; days = 0; }

    // Ici nous commençons à traiter les IDs donnés en argument
    int first_task = j;
    uint32_t nb_tasks = 0;
    while (j < argc && argv[j][0] != '-') {
        nb_tasks++;
        j++;
    }
    if (nb_tasks < 2) { close(fd); exit(1); }

    write_u16(fd, CB);
    write_u64(fd, minutes);
    write_u32(fd, hours);
    write_u8(fd, days);
    write_u16(fd, type);

    write_u32(fd, nb_tasks);
    for (uint32_t k = 0; k < nb_tasks; k++) {
        uint64_t id_value = strtoull(argv[first_task + k], NULL, 10);
        write_u64(fd, id_value);
    }
    close(fd);

    int fd2 = open(pipe_reply, O_RDONLY);
    if (fd2 < 0) { perror("combine open reply"); exit(1); }

    uint16_t ans;
    if (read_u16(fd2, &ans) < 0) { close(fd2); exit(1); }

    if (ans == ER) {
        uint16_t err;
        read_u16(fd2, &err);
        close(fd2);
        exit(1);
    }
    // On donne un nouvel ID à la tâche
    uint64_t new_id;
    if (read_u64(fd2, &new_id) < 0) { close(fd2); exit(1); }

    printf("%" PRIu64 "\n", new_id);
    close(fd2);

    i = j - 1; 
  } else if (strcmp(argv[i], "-rm") == 0) { //Fonction qui va nous permettre de suprimer une tâche, la majeur partie se passe dans le erraid
    if (i + 1 >= argc) return 1;
    uint64_t id = strtoull(argv[i + 1], NULL, 10);

    int fd = open(pipe_fin, O_WRONLY);
    if (fd < 0) { perror("-rm open req"); return 1; }

    if (write_u16(fd, RM) < 0) { perror("write RM"); close(fd); return 1; }
    if (write_u64(fd, id) < 0) { perror("write id"); close(fd); return 1; }
    close(fd);

    int fd2 = open(pipe_reply, O_RDONLY);
    if (fd2 < 0) { perror("-rm open reply"); return 1; }

    uint16_t ans;
    if (read_u16(fd2, &ans) < 0) { perror("read ans"); close(fd2); return 1; }

    if (ans == ER) {
      uint16_t err;
      read_u16(fd2, &err);   // NF/NR...
      close(fd2);
      return 1;
    }

      close(fd2);
      return 0;
  } else if (strcmp(argv[i], "-x") == 0) { //ici la commande qui nous renvoie les times exitcodes des tâches
      if (i + 1 >= argc) return 1;
      uint64_t id = strtoull(argv[i + 1], NULL, 10);

      int fd = open(pipe_fin, O_WRONLY);
      if (fd < 0) return 1;
      if (write_u16(fd, TX) < 0) { close(fd); return 1; }
      if (write_u64(fd, id) < 0) { close(fd); return 1; }
      close(fd);

      int fd2 = open(pipe_reply, O_RDONLY);
      if (fd2 < 0) return 1;

      uint16_t etat;
      if (read_u16(fd2, &etat) < 0) { close(fd2); return 1; }

      if (etat == ER) {
        uint16_t res;
        read_u16(fd2, &res);
        close(fd2);
        return 1;
      }

      // Récupération du nombre de tâches en cas de succès.
      uint32_t n;
      if (read_u32(fd2, &n) < 0) { close(fd2); return 1; }

      for (uint32_t k = 0; k < n; k++) { //ici c'est le travail de conversion vers une date lisible pour l'utilisateur afin de l'afficher dans le terminal
        uint64_t ts; //Le timestamp reçu
        uint16_t code; //Le code de return reçu
        if (read_u64(fd2, &ts) < 0) { close(fd2); return 1; }
        if (read_u16(fd2, &code) < 0) { close(fd2); return 1; }

        time_t t = (time_t)ts;
        struct tm tm_info;
        localtime_r(&t, &tm_info); //Ici c'est une conversion heure actuelle

        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_info); //Et là une conversion vers une date lisible pour l'utilisateur
        printf("%s %u\n", buf, (unsigned)code);
      }

      close(fd2);
      return 0;
  } else if (strcmp(argv[i], "-o") == 0) { //Afficher la sortie standard d'une tâche
    if (i + 1 >= argc) return 1;
    uint64_t id = strtoull(argv[i + 1], NULL, 10);

    int fd = open(pipe_fin, O_WRONLY);
    if (fd < 0) return 1;
    if (write_u16(fd, SO) < 0) { close(fd); return 1; }
    if (write_u64(fd, id) < 0) { close(fd); return 1; }
    close(fd);

    int fd2 = open(pipe_reply, O_RDONLY);
    if (fd2 < 0) return 1;

    uint16_t etat;
    if (read_u16(fd2, &etat) < 0) { close(fd2); return 1; }

    if (etat == ER) {
      uint16_t res;
      read_u16(fd2, &res);
      close(fd2);
      return 1;
    }

  uint32_t len; //Lecture de la taille du fichier stdout.
  if (read_u32(fd2, &len) < 0) { close(fd2); return 1; }

  char *buf = malloc(len);
  if (!buf) { close(fd2); return 1; }

  size_t off = 0;
  while (off < len) {
    ssize_t r = read(fd2, buf + off, len - off);
    if (r <= 0) { free(buf); close(fd2); return 1; }
    off += (size_t)r;
  }

  // écrire brut, même si ça contient \0
  size_t woff = 0;
  while (woff < len) {
    ssize_t w = write(STDOUT_FILENO, buf + woff, len - woff);
    if (w <= 0) { free(buf); close(fd2); return 1; }
    woff += (size_t)w;
  }

  free(buf);
  close(fd2);
  return 0;
} else if (strcmp(argv[i], "-e") == 0) { //Afficher la sortie erreur d'une tâche
  if (i + 1 >= argc) return 1;
  uint64_t id = strtoull(argv[i + 1], NULL, 10);

  int fd = open(pipe_fin, O_WRONLY);
  if (fd < 0) return 1;
  if (write_u16(fd, SE) < 0) { close(fd); return 1; }
  if (write_u64(fd, id) < 0) { close(fd); return 1; }
  close(fd);

  int fd2 = open(pipe_reply, O_RDONLY);
  if (fd2 < 0) return 1;

  uint16_t etat;
  if (read_u16(fd2, &etat) < 0) { close(fd2); return 1; }

  if (etat == ER) {
    uint16_t res;
    read_u16(fd2, &res);
    close(fd2);
    return 1;
  }

  uint32_t len;
  if (read_u32(fd2, &len) < 0) { close(fd2); return 1; }

  char *buf = malloc(len);
  if (!buf) { close(fd2); return 1; }

  size_t off = 0;
  while (off < len) {
    ssize_t r = read(fd2, buf + off, len - off);
    if (r <= 0) { free(buf); close(fd2); return 1; }
    off += (size_t)r;
  }

  size_t woff = 0;
  while (woff < len) {
    ssize_t w = write(STDOUT_FILENO, buf + woff, len - woff);
    if (w <= 0) { free(buf); close(fd2); return 1; }
    woff += (size_t)w;
  }

  free(buf);
  close(fd2);
  return 0;
} else if (strcmp(argv[i], "-q") == 0) { //Afin de faire quitter l'erraid et l'arrêter
  int fd = open(pipe_fin, O_WRONLY);
  if (fd < 0) { perror("-q open req"); return 1; }

  if (write_u16(fd, TM) < 0) {
    perror("write TM");
    close(fd);
    return 1;
  }
  close(fd);

  int fd2 = open(pipe_reply, O_RDONLY);
  if (fd2 < 0) { perror("-q open reply"); return 1; }

  uint16_t ans;
  if (read_u16(fd2, &ans) < 0) {
    perror("read ans");
    close(fd2);
    return 1;
  }

  if (ans == ER) {
    uint16_t err;
    read_u16(fd2, &err); // NF/NR...
    close(fd2);
    return 1;
  }

  close(fd2);
  return 0;
    }
  }
}

//