#include <stdint.h>
#include <signal.h>

#ifndef CONNECTION_MANAGER_H
#define CONNECTION_MANAGER_H

#include <sys/types.h>
#include <pthread.h>
#include <time.h>

#define MAX_CONNECTIONS 50

/* Connection Status */
typedef enum {
    CONN_ACTIVE = 1,
    CONN_FINISHED = 0
} ConnectionStatus;

/* Connection Information */
typedef struct {
    pid_t pid;
    char server_host[256];
    int server_port;
    time_t start_time;
    time_t end_time;
    int active;
    uint64_t requests_sent;
} ConnectionInfo;

/* Connection Manager */
typedef struct {
    ConnectionInfo connections[MAX_CONNECTIONS];
    int connection_count;
    int max_connections;
    pthread_mutex_t lock;
    
    /* Statistics */
    uint64_t total_connections;
    uint64_t active_connections;
} ConnectionManager;

/* Connection Manager Operations */
int cm_init(ConnectionManager *cm, int max_connections);
int cm_add_connection(ConnectionManager *cm, pid_t pid, 
                     const char *host, int port);
int cm_remove_connection(ConnectionManager *cm, pid_t pid);
int cm_mark_finished(ConnectionManager *cm, pid_t pid);
int cm_get_connection_count(ConnectionManager *cm);
int cm_is_full(ConnectionManager *cm);
void cm_list_connections(ConnectionManager *cm);
void cm_print_stats(ConnectionManager *cm);
void cm_kill_all(ConnectionManager *cm);
void cm_wait_all(ConnectionManager *cm);
void cm_cleanup(ConnectionManager *cm);

#endif /* CONNECTION_MANAGER_H */