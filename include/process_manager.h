#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include <sys/types.h>
#include <netinet/in.h>
#include <pthread.h>
#include <time.h>
#include <signal.h>
#include <sys/wait.h>
#define MAX_WORKERS 200

/* Worker Status */
typedef enum {
    WORKER_ACTIVE = 1,
    WORKER_FINISHED = 0
} WorkerStatus;

/* Worker Information */
typedef struct {
    pid_t pid;
    struct sockaddr_in client_addr;
    time_t start_time;
    time_t end_time;
    int active;
    uint64_t requests_handled;
} WorkerInfo;

/* Process Manager */
typedef struct {
    WorkerInfo workers[MAX_WORKERS];
    int worker_count;
    int max_workers;
    pthread_mutex_t lock;
    
    /* Statistics */
    uint64_t total_workers;
    uint64_t active_workers;
} ProcessManager;

/* Process Manager Operations */
int pm_init(ProcessManager *pm, int max_workers);
int pm_add_worker(ProcessManager *pm, pid_t pid, struct sockaddr_in *client_addr);
int pm_remove_worker(ProcessManager *pm, pid_t pid);
int pm_mark_finished(ProcessManager *pm, pid_t pid);
int pm_get_worker_count(ProcessManager *pm);
int pm_is_full(ProcessManager *pm);
void pm_list_workers(ProcessManager *pm);
void pm_print_stats(ProcessManager *pm);
void pm_kill_all(ProcessManager *pm);
void pm_wait_all(ProcessManager *pm);
void pm_cleanup(ProcessManager *pm);

/* Worker notification */
void pm_worker_notify_exit(int status);

#endif /* PROCESS_MANAGER_H */