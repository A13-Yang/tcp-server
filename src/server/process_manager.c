
#include "process_manager.h"
#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>

/* Initialize process manager */
int pm_init(ProcessManager *pm, int max_workers) {
    if (!pm || max_workers <= 0 || max_workers > MAX_WORKERS) {
        LOG_ERROR("Invalid parameters for process manager");
        return -1;
    }
    
    memset(pm, 0, sizeof(ProcessManager));
    pm->max_workers = max_workers;
    pthread_mutex_init(&pm->lock, NULL);
    
    LOG_INFO("Process Manager initialized (max workers: %d)", max_workers);
    return 0;
}

/* Add new worker to manager */
int pm_add_worker(ProcessManager *pm, pid_t pid, struct sockaddr_in *client_addr) {
    if (!pm || pid <= 0) {
        return -1;
    }
    
    pthread_mutex_lock(&pm->lock);
    
    if (pm->worker_count >= pm->max_workers) {
        pthread_mutex_unlock(&pm->lock);
        LOG_WARN("Worker limit reached (%d/%d)", pm->worker_count, pm->max_workers);
        return -1;
    }
    
    /* Find empty slot */
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid == 0) {
            pm->workers[i].pid = pid;
            if (client_addr) {
                memcpy(&pm->workers[i].client_addr, client_addr, 
                       sizeof(struct sockaddr_in));
            }
            pm->workers[i].start_time = time(NULL);
            pm->workers[i].active = WORKER_ACTIVE;
            pm->workers[i].requests_handled = 0;
            
            pm->worker_count++;
            pm->total_workers++;
            pm->active_workers++;
            
            LOG_INFO("Added worker PID=%d (total: %d, active: %lu)", 
                    pid, pm->worker_count, pm->active_workers);
            
            if (client_addr) {
                LOG_DEBUG("  Client: %s:%d",
                         inet_ntoa(client_addr->sin_addr),
                         ntohs(client_addr->sin_port));
            }
            
            pthread_mutex_unlock(&pm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&pm->lock);
    LOG_ERROR("No available slot for worker");
    return -1;
}

/* Remove worker from manager */
int pm_remove_worker(ProcessManager *pm, pid_t pid) {
    if (!pm || pid <= 0) {
        return -1;
    }
    
    pthread_mutex_lock(&pm->lock);
    
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid == pid) {
            time_t duration = time(NULL) - pm->workers[i].start_time;
            
            LOG_INFO("Removing worker PID=%d (duration: %ld sec, requests: %lu)",
                    pid, duration, pm->workers[i].requests_handled);
            
            memset(&pm->workers[i], 0, sizeof(WorkerInfo));
            pm->worker_count--;
            
            if (pm->active_workers > 0) {
                pm->active_workers--;
            }
            
            pthread_mutex_unlock(&pm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&pm->lock);
    LOG_WARN("Worker PID=%d not found in manager", pid);
    return -1;
}

/* Mark worker as finished (but keep in table for stats) */
int pm_mark_finished(ProcessManager *pm, pid_t pid) {
    if (!pm || pid <= 0) {
        return -1;
    }
    
    pthread_mutex_lock(&pm->lock);
    
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid == pid && pm->workers[i].active) {
            pm->workers[i].active = WORKER_FINISHED;
            pm->workers[i].end_time = time(NULL);
            
            if (pm->active_workers > 0) {
                pm->active_workers--;
            }
            
            LOG_DEBUG("Marked worker PID=%d as finished", pid);
            pthread_mutex_unlock(&pm->lock);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&pm->lock);
    return -1;
}

/* Get active worker count */
int pm_get_worker_count(ProcessManager *pm) {
    if (!pm) return -1;
    
    pthread_mutex_lock(&pm->lock);
    int count = pm->worker_count;
    pthread_mutex_unlock(&pm->lock);
    
    return count;
}

/* Check if process manager is full */
int pm_is_full(ProcessManager *pm) {
    if (!pm) return 1;
    
    pthread_mutex_lock(&pm->lock);
    int full = (pm->worker_count >= pm->max_workers);
    pthread_mutex_unlock(&pm->lock);
    
    return full;
}

/* List all workers */
void pm_list_workers(ProcessManager *pm) {
    if (!pm) return;
    
    pthread_mutex_lock(&pm->lock);
    
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║                    Active Workers                          ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║ PID      Client Address       Started      Requests       ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    
    int displayed = 0;
    time_t now = time(NULL);
    
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid != 0 && pm->workers[i].active) {
            char addr_str[32];
            snprintf(addr_str, sizeof(addr_str), "%s:%d",
                    inet_ntoa(pm->workers[i].client_addr.sin_addr),
                    ntohs(pm->workers[i].client_addr.sin_port));
            
            time_t uptime = now - pm->workers[i].start_time;
            
            printf("║ %-8d %-18s %-5ld sec   %-10lu    ║\n",
                   pm->workers[i].pid,
                   addr_str,
                   uptime,
                   pm->workers[i].requests_handled);
            
            displayed++;
        }
    }
    
    if (displayed == 0) {
        printf("║                    No active workers                       ║\n");
    }
    
    printf("╚════════════════════════════════════════════════════════════╝\n");
    printf("Total Active: %d / %d\n", pm->worker_count, pm->max_workers);
    printf("\n");
    
    pthread_mutex_unlock(&pm->lock);
}

/* Print statistics */
void pm_print_stats(ProcessManager *pm) {
    if (!pm) return;
    
    pthread_mutex_lock(&pm->lock);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║      Process Manager Statistics       ║\n");
    printf("╠════════════════════════════════════════╣\n");
    printf("║ Total Workers:   %-20lu ║\n", pm->total_workers);
    printf("║ Active Workers:  %-20lu ║\n", pm->active_workers);
    printf("║ Current Count:   %-20d ║\n", pm->worker_count);
    printf("║ Max Workers:     %-20d ║\n", pm->max_workers);
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    pthread_mutex_unlock(&pm->lock);
}

/* Kill all workers */
void pm_kill_all(ProcessManager *pm) {
    if (!pm) return;
    
    pthread_mutex_lock(&pm->lock);
    
    LOG_INFO("Terminating all workers...");
    
    int killed = 0;
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid != 0 && pm->workers[i].active) {
            LOG_DEBUG("Sending SIGTERM to worker PID=%d", pm->workers[i].pid);
            kill(pm->workers[i].pid, SIGTERM);
            killed++;
        }
    }
    
    LOG_INFO("Sent SIGTERM to %d workers", killed);
    
    pthread_mutex_unlock(&pm->lock);
}

/* Wait for all workers to finish */
void pm_wait_all(ProcessManager *pm) {
    if (!pm) return;
    
    LOG_INFO("Waiting for all workers to exit...");
    
    pthread_mutex_lock(&pm->lock);
    int active_count = 0;
    for (int i = 0; i < MAX_WORKERS; i++) {
        if (pm->workers[i].pid != 0 && pm->workers[i].active) {
            active_count++;
        }
    }
    pthread_mutex_unlock(&pm->lock);
    
    LOG_DEBUG("Active workers to wait for: %d", active_count);
    
    int status;
    pid_t pid;
    int count = 0;
    int wait_count = 0;
    
    /* Wait with timeout to avoid infinite blocking */
    while (wait_count < 5) {
        pid = waitpid(-1, &status, WNOHANG);
        
        if (pid > 0) {
            pm_remove_worker(pm, pid);
            count++;
            wait_count = 0; /* Reset timeout counter */
            
            if (WIFEXITED(status)) {
                LOG_DEBUG("Worker PID=%d exited with status %d", pid, WEXITSTATUS(status));
            } else if (WIFSIGNALED(status)) {
                LOG_DEBUG("Worker PID=%d terminated by signal %d", pid, WTERMSIG(status));
            }
        } else if (pid == 0) {
            /* No child changed state */
            pthread_mutex_lock(&pm->lock);
            int still_active = 0;
            for (int i = 0; i < MAX_WORKERS; i++) {
                if (pm->workers[i].pid != 0 && pm->workers[i].active) {
                    still_active++;
                }
            }
            pthread_mutex_unlock(&pm->lock);
            
            if (still_active == 0) {
                break; /* All workers finished */
            }
            
            usleep(100000); /* Sleep 100ms */
            wait_count++;
        } else {
            /* Error or no more children */
            break;
        }
    }
    
    LOG_INFO("All %d workers have exited (active_count was: %d)", count, active_count);
}

/* Cleanup process manager */
void pm_cleanup(ProcessManager *pm) {
    if (!pm) return;
    
    pthread_mutex_destroy(&pm->lock);
    LOG_DEBUG("Process manager cleanup completed");
}

/* Worker notification (called from worker process) */
void pm_worker_notify_exit(int status) {
    /* This can be used for IPC if needed */
    LOG_DEBUG("Worker exiting with status %d", status);
}