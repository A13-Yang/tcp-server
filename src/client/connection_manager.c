#include <signal.h>

#include "connection_manager.h"
#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

/* Initialize connection manager */
int cm_init(ConnectionManager *cm, int max_connections) {
    if (!cm || max_connections <= 0 || max_connections > MAX_CONNECTIONS) {
        LOG_ERROR("Invalid parameters for connection manager");
        return -1;
    }
    
    memset(cm, 0, sizeof(ConnectionManager));
    cm->max_connections = max_connections;
    pthread_mutex_init(&cm->lock, NULL);
    
    LOG_INFO("Connection Manager initialized (max: %d)", max_connections);
    return 0;
}

/* Add new connection */
int cm_add_connection(ConnectionManager *cm, pid_t pid,
                     const char *host, int port) {
    if (!cm || pid <= 0 || !host) {
        return -1;
    }
    
    pthread_mutex_lock(&cm->lock);
    
    if (cm->connection_count >= cm->max_connections) {
        pthread_mutex_unlock(&cm->lock);
        LOG_WARN("Connection limit reached (%d/%d)", 
                cm->connection_count, cm->max_connections);
        return -1;
    }
    
    /* Find empty slot */
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (cm->connections[i].pid == 0) {
            cm->connections[i].pid = pid;
            strncpy(cm->connections[i].server_host, host, 
                   sizeof(cm->connections[i].server_host) - 1);
            cm->connections[i].server_port = port;
            cm->connections[i].start_time = time(NULL);
            cm->connections[i].active = CONN_ACTIVE;
            cm->connections[i].requests_sent = 0;
            
            cm->connection_count++;
            cm->total_connections++;
            cm->active_connections++;
            
            LOG_INFO("Added connection PID=%d to %s:%d (total: %d)",
                    pid, host, port, cm->connection_count);
            
            pthread_mutex_unlock(&cm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&cm->lock);
    return -1;
}

/* Remove connection */
int cm_remove_connection(ConnectionManager *cm, pid_t pid) {
    if (!cm || pid <= 0) {
        return -1;
    }
    
    pthread_mutex_lock(&cm->lock);
    
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (cm->connections[i].pid == pid) {
            time_t duration = time(NULL) - cm->connections[i].start_time;
            
            LOG_INFO("Removing connection PID=%d (duration: %ld sec)",
                    pid, duration);
            
            memset(&cm->connections[i], 0, sizeof(ConnectionInfo));
            cm->connection_count--;
            
            if (cm->active_connections > 0) {
                cm->active_connections--;
            }
            
            pthread_mutex_unlock(&cm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&cm->lock);
    return -1;
}

/* Mark connection as finished */
int cm_mark_finished(ConnectionManager *cm, pid_t pid) {
    if (!cm || pid <= 0) {
        return -1;
    }
    
    pthread_mutex_lock(&cm->lock);
    
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (cm->connections[i].pid == pid && cm->connections[i].active) {
            cm->connections[i].active = CONN_FINISHED;
            cm->connections[i].end_time = time(NULL);
            
            if (cm->active_connections > 0) {
                cm->active_connections--;
            }
            
            LOG_DEBUG("Marked connection PID=%d as finished", pid);
            pthread_mutex_unlock(&cm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&cm->lock);
    return -1;
}

/* Get connection count */
int cm_get_connection_count(ConnectionManager *cm) {
    if (!cm) return -1;
    
    pthread_mutex_lock(&cm->lock);
    int count = cm->connection_count;
    pthread_mutex_unlock(&cm->lock);
    
    return count;
}

/* Check if full */
int cm_is_full(ConnectionManager *cm) {
    if (!cm) return 1;
    
    pthread_mutex_lock(&cm->lock);
    int full = (cm->connection_count >= cm->max_connections);
    pthread_mutex_unlock(&cm->lock);
    
    return full;
}

/* List all connections */
void cm_list_connections(ConnectionManager *cm) {
    if (!cm) return;
    
    pthread_mutex_lock(&cm->lock);
    
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║                  Active Connections                        ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║ PID      Server              Port     Started    Requests ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    
    int displayed = 0;
    time_t now = time(NULL);
    
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (cm->connections[i].pid != 0 && cm->connections[i].active) {
            time_t uptime = now - cm->connections[i].start_time;
            
            printf("║ %-8d %-20s %-8d %-5ld sec %-8lu║\n",
                   cm->connections[i].pid,
                   cm->connections[i].server_host,
                   cm->connections[i].server_port,
                   uptime,
                   cm->connections[i].requests_sent);
            
            displayed++;
        }
    }
    
    if (displayed == 0) {
        printf("║                  No active connections                     ║\n");
    }
    
    printf("╚════════════════════════════════════════════════════════════╝\n");
    printf("Total Active: %d / %d\n", cm->connection_count, cm->max_connections);
    printf("\n");
    
    pthread_mutex_unlock(&cm->lock);
}

/* Print statistics */
void cm_print_stats(ConnectionManager *cm) {
    if (!cm) return;
    
    pthread_mutex_lock(&cm->lock);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║   Connection Manager Statistics       ║\n");
    printf("╠════════════════════════════════════════╣\n");
    printf("║ Total Connections: %-19lu ║\n", cm->total_connections);
    printf("║ Active Connections: %-18lu ║\n", cm->active_connections);
    printf("║ Current Count:     %-19d ║\n", cm->connection_count);
    printf("║ Max Connections:   %-19d ║\n", cm->max_connections);
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    pthread_mutex_unlock(&cm->lock);
}

/* Kill all connections */
void cm_kill_all(ConnectionManager *cm) {
    if (!cm) return;
    
    pthread_mutex_lock(&cm->lock);
    
    LOG_INFO("Terminating all connections...");
    
    int killed = 0;
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (cm->connections[i].pid != 0 && cm->connections[i].active) {
            LOG_DEBUG("Sending SIGTERM to connection PID=%d", 
                     cm->connections[i].pid);
            kill(cm->connections[i].pid, SIGTERM);
            killed++;
        }
    }
    
    LOG_INFO("Sent SIGTERM to %d connections", killed);
    
    pthread_mutex_unlock(&cm->lock);
}

/* Wait for all connections */
void cm_wait_all(ConnectionManager *cm) {
    if (!cm) return;
    
    LOG_INFO("Waiting for all connections to close...");
    
    int status;
    pid_t pid;
    int count = 0;
    
    while ((pid = wait(&status)) > 0) {
        cm_remove_connection(cm, pid);
        count++;
        
        LOG_DEBUG("Connection PID=%d closed", pid);
    }
    
    LOG_INFO("All %d connections closed", count);
}

/* Cleanup */
void cm_cleanup(ConnectionManager *cm) {
    if (!cm) return;
    
    pthread_mutex_destroy(&cm->lock);
    LOG_DEBUG("Connection manager cleanup completed");
}