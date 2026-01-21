# Daemon System Architecture (C)

Un démon (service d'arrière-plan) développé en C pur, conçu pour gérer l'exécution planifiée et concurrente de tâches via une architecture Client/Serveur.

Ce projet met en œuvre les concepts fondamentaux de la programmation système sous Linux.

## 🛠 Compétences Techniques Mises en Œuvre
* **Architecture Client/Serveur :** Communication asynchrone via IPC (Named Pipes / FIFO).
* **Gestion des Processus :** Utilisation avancée de `fork`, `exec` et `waitpid` pour la gestion concurrente des tâches.
* **Protocole Binaire Custom :** Implémentation manuelle d'un protocole réseau (Big Endian) avec gestion précise des octets (`uint64`, `uint32`...).
* **Signaux & Interruptions :** Gestion robuste des signaux (`SIGINT`, `SIGTERM`) pour un arrêt propre du démon.
* **Mémoire :** Allocation dynamique et nettoyage mémoire manuel (pas de fuites).

## 🚀 Fonctionnalités
1.  **Planification :** Exécution de tâches selon des critères temporels (Cron-like).
2.  **Parallélisme :** Exécution simultanée de plusieurs sous-tâches (Pipelines, Séquences).
3.  **Persistance :** Stockage des logs d'exécution (code de retour, timestamps) et gestion des flux standards (`stdout`/`stderr`).

## 📦 Structure du Code
* `erraid.c` : Point d'entrée du démon et boucle principale.
* `pipereadwrite.c` : Gestion bas niveau des échanges binaires.
* `signals.c` : Handler pour intercepter les interruptions système.
* `tasks.c` : Logique métier et gestion des structures de tâches.

## ⚙️ Compilation et Exécution

```bash
# Compiler le projet
make distclean
make

# Lancer le démon
./erraid -R aborescence-à-tester

# Lancer le client
./tadmor -R aborescence-à-tester