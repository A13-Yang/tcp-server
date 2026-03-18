#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <getopt.h>
#include "protocol.h"
#include "logger.h"
#include "sysinfo.h"
#include "common.h"
#include "process_manager.h"

ProcessManager g_pm;

/* Global server state */
volatile sig_atomic_t server_running = 1;
static uint32_t g_sequence_id = 0;

/* Signal handlers */
void signal_handler(int signum) {
    LOG_INFO("Received signal %d, shutting down...", signum);
    server_running = 0;
}

void sigchld_handler(int signum) {
    (void)signum;
    int saved_errno = errno;  /* 保存 errno */
    int status;
    pid_t pid;
    
    /* 收割所有已結束的子進程 */
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        if (WIFEXITED(status)) {
            LOG_INFO("Child process %d exited with status %d", 
                    pid, WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            LOG_INFO("Child process %d terminated by signal %d", 
                    pid, WTERMSIG(status));
        }
        
        /* 從進程管理器中移除 worker */
        pm_remove_worker(&g_pm, pid);
    }
    
    errno = saved_errno;  /* 恢復 errno */
}

/* Process request and generate response */
int process_request(const char *request_data, char *response_data, size_t response_size) {
    if (!request_data || !response_data || response_size == 0) {
        return -1;
    }
    
    /* First byte is request type */
    uint8_t req_type = (uint8_t)request_data[0];
    
    LOG_DEBUG("Processing request type: 0x%02X", req_type);
    
    switch (req_type) {
        case REQ_SYSTEM_INFO:
            LOG_INFO("Handling REQ_SYSTEM_INFO");
            return get_system_info(response_data, response_size);
            
        case REQ_CPU_USAGE:
            LOG_INFO("Handling REQ_CPU_USAGE");
            return get_cpu_usage(response_data, response_size);
            
        case REQ_MEMORY_INFO:
            LOG_INFO("Handling REQ_MEMORY_INFO");
            return get_memory_info(response_data, response_size);
            
        case REQ_DISK_INFO:
            LOG_INFO("Handling REQ_DISK_INFO");
            return get_disk_info(response_data, response_size);
            
        case REQ_ECHO:
            LOG_INFO("Handling REQ_ECHO");
            /* Echo back the data (skip first byte which is request type) */
            snprintf(response_data, response_size, "ECHO: %s", request_data + 1);
            return 0;
            
        default:
            LOG_WARN("Unknown request type: 0x%02X", req_type);
            snprintf(response_data, response_size, "ERROR: Unknown request type");
            return -1;
    }
}

/* Handle client in child process */
void handle_client(int client_fd, struct sockaddr_in *client_addr) {
    LOG_INFO("Child process %d handling client %s:%d",
             getpid(),
             inet_ntoa(client_addr->sin_addr),
             ntohs(client_addr->sin_port));
    
    ProtocolHeader header;
    char payload[MAX_PAYLOAD_SIZE];
    char response[MAX_PAYLOAD_SIZE];
    
    /* Send handshake */
    if (protocol_create_header(&header, MSG_TYPE_HANDSHAKE, g_sequence_id++, 0) == 0) {
        protocol_send_message(client_fd, &header, NULL);
        LOG_DEBUG("Sent handshake to client");
    }
    
    /* Main message loop */
    while (1) {
        memset(&header, 0, sizeof(header));
        memset(payload, 0, sizeof(payload));
        memset(response, 0, sizeof(response));
        
        int ret = protocol_recv_message(client_fd, &header, payload, sizeof(payload));
        
        if (ret == 0) {
            LOG_INFO("Client disconnected");
            break;
        }
        
        if (ret < 0) {
            LOG_ERROR("Failed to receive message");
            break;
        }
        
        /* Process message based on type */
        switch (header.msg_type) {
            case MSG_TYPE_REQUEST: {
                LOG_INFO("Processing request from client");
                
                /* Process the request and generate response */
                if (process_request(payload, response, sizeof(response)) == 0) {
                    /* Send successful response */
                    ProtocolHeader resp_header;
                    protocol_create_header(&resp_header, MSG_TYPE_RESPONSE,
                                         header.sequence_id, strlen(response) + 1);
                    protocol_send_message(client_fd, &resp_header, response);
                    LOG_DEBUG("Sent response to client");
                } else {
                    /* Send error response */
                    ProtocolHeader err_header;
                    const char *err_msg = "Failed to process request";
                    protocol_create_header(&err_header, MSG_TYPE_ERROR,
                                         header.sequence_id, strlen(err_msg) + 1);
                    protocol_send_message(client_fd, &err_header, err_msg);
                    LOG_ERROR("Failed to process request");
                }
                break;
            }
            
            case MSG_TYPE_DISCONNECT:
                LOG_INFO("Client requested disconnect");
                protocol_create_header(&header, MSG_TYPE_DISCONNECT, 
                                     g_sequence_id++, 0);
                protocol_send_message(client_fd, &header, NULL);
                goto cleanup;
                
            case MSG_TYPE_HEARTBEAT:
                LOG_TRACE("Received heartbeat");
                protocol_send_message(client_fd, &header, NULL);
                break;
                
            default:
                LOG_WARN("Unknown message type: %d", header.msg_type);
                break;
        }
    }
    
cleanup:
    close(client_fd);
    LOG_INFO("Client handler finished");
}

/* Print usage */
void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n", prog);
    printf("\nOptions:\n");
    printf("  -p, --port PORT      Listen port (default: %d)\n", DEFAULT_PORT);
    printf("  -l, --log-level N    Log level 0-5 (default: 2=INFO)\n");
    printf("  -f, --log-file PATH  Log to file\n");
    printf("  -h, --help           Show this help\n");
    printf("\nLog Levels:\n");
    printf("  0: TRACE  1: DEBUG  2: INFO  3: WARN  4: ERROR  5: FATAL\n");
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    LogLevel log_level = LOG_LEVEL_INFO;
    char log_file[256] = {0};

    /* Parse arguments */
    static struct option long_options[] = {
        {"port", required_argument, 0, 'p'},
        {"log-level", required_argument, 0, 'l'},
        {"log-file", required_argument, 0, 'f'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };
    
    int opt;
    while ((opt = getopt_long(argc, argv, "p:l:f:h", long_options, NULL)) != -1) {
        switch (opt) {
            case 'p':
                port = atoi(optarg);
                break;
            case 'l':
                log_level = atoi(optarg);
                break;
            case 'f':
                strncpy(log_file, optarg, sizeof(log_file) - 1);
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }
    
    /* Initialize logger */
    logger_init(log_file[0] ? log_file : NULL, log_level);
    
    LOG_INFO("========================================");
    LOG_INFO("TCP Server - Phase 4");
    LOG_INFO("========================================");
    LOG_INFO("Port: %d", port);
    LOG_INFO("Log Level: %d", log_level);
    LOG_INFO("Features: System Info Queries");
#ifdef ENABLE_DEBUG
    LOG_INFO("Debug Build: YES");
#else
    LOG_INFO("Debug Build: NO");
#endif
    LOG_INFO("========================================");
    
    /* Initialize process manager */ 
    pm_init(&g_pm, MAX_WORKERS);
    LOG_INFO("Process Manager initialized (max workers: %d)", MAX_WORKERS);
    
    /* Initialize protocol */
    protocol_init();
    
    /* Setup signals */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGCHLD, sigchld_handler);
    signal(SIGPIPE, SIG_IGN);
    LOG_INFO("Signal handlers configured");
    
    /* Create socket */
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        LOG_FATAL("Failed to create socket: %s", strerror(errno));
        return 1;
    }
    
    /* Set socket options */
    int opt_val = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val, sizeof(opt_val));
    
    /* Bind */
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        LOG_FATAL("Bind failed: %s", strerror(errno));
        close(server_fd);
        return 1;
    }
    
    /* Listen */
    if (listen(server_fd, MAX_CLIENTS) < 0) {
        LOG_FATAL("Listen failed: %s", strerror(errno));
        close(server_fd);
        return 1;
    }
    
    LOG_INFO("Server listening on 0.0.0.0:%d", port);
    LOG_INFO("Ready to handle system info queries");
    LOG_INFO("Press Ctrl+C to stop");
    
    /* Main accept loop */
    int client_count = 0;
    while (server_running) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addr_len);
        
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            LOG_ERROR("Accept failed: %s", strerror(errno));
            continue;
        }
        
        client_count++;
        LOG_INFO("Connection #%d from %s:%d",
                 client_count,
                 inet_ntoa(client_addr.sin_addr),
                 ntohs(client_addr.sin_port));
        
        /* Fork child */
        pid_t pid = fork();
        
        if (pid < 0) {
            LOG_ERROR("Fork failed: %s", strerror(errno));
            close(client_fd);
            continue;
        }
        
        if (pid == 0) {
            /* Child process */
            close(server_fd);
            handle_client(client_fd, &client_addr);
            exit(0);
        }
        
        /* Parent process: 註冊 Worker */
        pm_add_worker(&g_pm, pid, &client_addr);
        close(client_fd);
        LOG_DEBUG("Forked child process %d", pid);
    }
    
    /* Cleanup */
    LOG_INFO("Server shutting down...");
    close(server_fd);
    
    /* 終止所有 worker 進程 */
    LOG_INFO("Terminating all workers...");
    int worker_count_before = pm_get_worker_count(&g_pm);
    LOG_INFO("Current worker count: %d", worker_count_before);
    
    pm_kill_all(&g_pm);
    LOG_INFO("Sent SIGTERM to all workers");
    
    /* 等待所有 worker 結束 (最多等待 5 秒) */
    LOG_INFO("Waiting for all workers to exit...");
    int timeout = 5;
    
    while (timeout > 0) {
        int current_count = pm_get_worker_count(&g_pm);
        if (current_count == 0) {
            LOG_INFO("All workers exited cleanly");
            break;
        }
        
        LOG_DEBUG("Still waiting for %d workers... (%d seconds left)", 
                 current_count, timeout);
        
        /* 收割殘留的僵屍進程 */
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            pm_remove_worker(&g_pm, pid);
        }
        
        sleep(1);
        timeout--;
    }
    
    int worker_count_after = pm_get_worker_count(&g_pm);
    LOG_INFO("All %d workers have exited (active_count was: %d)", 
             worker_count_before - worker_count_after, worker_count_before);
    
    /* 如果還有殘留進程，強制終止 */
    if (worker_count_after > 0) {
        LOG_WARN("Force killing %d remaining workers...", worker_count_after);
        
        /* 發送 SIGKILL 給所有殘留的 worker */
        for (int i = 0; i < g_pm.worker_count; i++) {
            if (g_pm.workers[i].active) {
                LOG_WARN("Force killing worker PID %d", g_pm.workers[i].pid);
                kill(g_pm.workers[i].pid, SIGKILL);
            }
        }
        
        sleep(1);
        
        /* 最後收割 */
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            pm_remove_worker(&g_pm, pid);
        }
    }
    
    /* 顯示最終統計 */
    pm_print_stats(&g_pm);
    
    /* 清理進程管理器 */
    pm_cleanup(&g_pm);
    
    protocol_cleanup();
    logger_cleanup();
    
    LOG_INFO("Server stopped");
    return 0;
}
// #include <stdio.h>
// #include <stdlib.h>
// #include <string.h>
// #include <unistd.h>
// #include <signal.h>
// #include <sys/wait.h>
// #include <sys/socket.h>
// #include <netinet/in.h>
// #include <arpa/inet.h>
// #include <errno.h>
// #include <getopt.h>
// #include "protocol.h"
// #include "logger.h"
// #include "sysinfo.h"
// #include "common.h"
// #include "process_manager.h"

// ProcessManager g_pm;

// /* Global server state */
// volatile sig_atomic_t server_running = 1;
// static uint32_t g_sequence_id = 0;

// /* Signal handlers */
// void signal_handler(int signum) {
//     LOG_INFO("Received signal %d, shutting down...", signum);
//     server_running = 0;
// }

// void sigchld_handler(int signum) {
//     (void)signum;
//     int status;
//     pid_t pid;
//     while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
//         LOG_DEBUG("Child process %d exited with status %d", pid, status);
//     }
// }

// /* Process request and generate response */
// int process_request(const char *request_data, char *response_data, size_t response_size) {
//     if (!request_data || !response_data || response_size == 0) {
//         return -1;
//     }
    
//     /* First byte is request type */
//     uint8_t req_type = (uint8_t)request_data[0];
    
//     LOG_DEBUG("Processing request type: 0x%02X", req_type);
    
//     switch (req_type) {
//         case REQ_SYSTEM_INFO:
//             LOG_INFO("Handling REQ_SYSTEM_INFO");
//             return get_system_info(response_data, response_size);
            
//         case REQ_CPU_USAGE:
//             LOG_INFO("Handling REQ_CPU_USAGE");
//             return get_cpu_usage(response_data, response_size);
            
//         case REQ_MEMORY_INFO:
//             LOG_INFO("Handling REQ_MEMORY_INFO");
//             return get_memory_info(response_data, response_size);
            
//         case REQ_DISK_INFO:
//             LOG_INFO("Handling REQ_DISK_INFO");
//             return get_disk_info(response_data, response_size);
            
//         case REQ_ECHO:
//             LOG_INFO("Handling REQ_ECHO");
//             /* Echo back the data (skip first byte which is request type) */
//             snprintf(response_data, response_size, "ECHO: %s", request_data + 1);
//             return 0;
            
//         default:
//             LOG_WARN("Unknown request type: 0x%02X", req_type);
//             snprintf(response_data, response_size, "ERROR: Unknown request type");
//             return -1;
//     }
// }

// /* Handle client in child process */
// void handle_client(int client_fd, struct sockaddr_in *client_addr) {
//     LOG_INFO("Child process %d handling client %s:%d",
//              getpid(),
//              inet_ntoa(client_addr->sin_addr),
//              ntohs(client_addr->sin_port));
    
//     ProtocolHeader header;
//     char payload[MAX_PAYLOAD_SIZE];
//     char response[MAX_PAYLOAD_SIZE];
    
//     /* Send handshake */
//     if (protocol_create_header(&header, MSG_TYPE_HANDSHAKE, g_sequence_id++, 0) == 0) {
//         protocol_send_message(client_fd, &header, NULL);
//         LOG_DEBUG("Sent handshake to client");
//     }
    
//     /* Main message loop */
//     while (1) {
//         memset(&header, 0, sizeof(header));
//         memset(payload, 0, sizeof(payload));
//         memset(response, 0, sizeof(response));
        
//         int ret = protocol_recv_message(client_fd, &header, payload, sizeof(payload));
        
//         if (ret == 0) {
//             LOG_INFO("Client disconnected");
//             break;
//         }
        
//         if (ret < 0) {
//             LOG_ERROR("Failed to receive message");
//             break;
//         }
        
//         /* Process message based on type */
//         switch (header.msg_type) {
//             case MSG_TYPE_REQUEST: {
//                 LOG_INFO("Processing request from client");
                
//                 /* Process the request and generate response */
//                 if (process_request(payload, response, sizeof(response)) == 0) {
//                     /* Send successful response */
//                     ProtocolHeader resp_header;
//                     protocol_create_header(&resp_header, MSG_TYPE_RESPONSE,
//                                          header.sequence_id, strlen(response) + 1);
//                     protocol_send_message(client_fd, &resp_header, response);
//                     LOG_DEBUG("Sent response to client");
//                 } else {
//                     /* Send error response */
//                     ProtocolHeader err_header;
//                     const char *err_msg = "Failed to process request";
//                     protocol_create_header(&err_header, MSG_TYPE_ERROR,
//                                          header.sequence_id, strlen(err_msg) + 1);
//                     protocol_send_message(client_fd, &err_header, err_msg);
//                     LOG_ERROR("Failed to process request");
//                 }
//                 break;
//             }
            
//             case MSG_TYPE_DISCONNECT:
//                 LOG_INFO("Client requested disconnect");
//                 protocol_create_header(&header, MSG_TYPE_DISCONNECT, 
//                                      g_sequence_id++, 0);
//                 protocol_send_message(client_fd, &header, NULL);
//                 goto cleanup;
                
//             case MSG_TYPE_HEARTBEAT:
//                 LOG_TRACE("Received heartbeat");
//                 protocol_send_message(client_fd, &header, NULL);
//                 break;
                
//             default:
//                 LOG_WARN("Unknown message type: %d", header.msg_type);
//                 break;
//         }
//     }
    
// cleanup:
//     close(client_fd);
//     LOG_INFO("Client handler finished");
// }

// /* Print usage */
// void print_usage(const char *prog) {
//     printf("Usage: %s [OPTIONS]\n", prog);
//     printf("\nOptions:\n");
//     printf("  -p, --port PORT      Listen port (default: %d)\n", DEFAULT_PORT);
//     printf("  -l, --log-level N    Log level 0-5 (default: 2=INFO)\n");
//     printf("  -f, --log-file PATH  Log to file\n");
//     printf("  -h, --help           Show this help\n");
//     printf("\nLog Levels:\n");
//     printf("  0: TRACE  1: DEBUG  2: INFO  3: WARN  4: ERROR  5: FATAL\n");
// }

// int main(int argc, char *argv[]) {
//     int port = DEFAULT_PORT;
//     LogLevel log_level = LOG_LEVEL_INFO;
//     char log_file[256] = {0};

//     /* Parse arguments */
//     static struct option long_options[] = {
//         {"port", required_argument, 0, 'p'},
//         {"log-level", required_argument, 0, 'l'},
//         {"log-file", required_argument, 0, 'f'},
//         {"help", no_argument, 0, 'h'},
//         {0, 0, 0, 0}
//     };
    
//     int opt;
//     while ((opt = getopt_long(argc, argv, "p:l:f:h", long_options, NULL)) != -1) {
//         switch (opt) {
//             case 'p':
//                 port = atoi(optarg);
//                 break;
//             case 'l':
//                 log_level = atoi(optarg);
//                 break;
//             case 'f':
//                 strncpy(log_file, optarg, sizeof(log_file) - 1);
//                 break;
//             case 'h':
//                 print_usage(argv[0]);
//                 return 0;
//             default:
//                 print_usage(argv[0]);
//                 return 1;
//         }
//     }
    
//     /* Initialize process manager */ 
//     pm_init(&g_pm, MAX_WORKERS);

//     /* Initialize logger */
//     logger_init(log_file[0] ? log_file : NULL, log_level);
    
//     LOG_INFO("========================================");
//     LOG_INFO("TCP Server - Phase 4");
//     LOG_INFO("========================================");
//     LOG_INFO("Port: %d", port);
//     LOG_INFO("Log Level: %d", log_level);
//     LOG_INFO("Features: System Info Queries");
// #ifdef ENABLE_DEBUG
//     LOG_INFO("Debug Build: YES");
// #else
//     LOG_INFO("Debug Build: NO");
// #endif
//     LOG_INFO("========================================");
    
//     /* Initialize protocol */
//     protocol_init();
    
//     /* Setup signals */
//     signal(SIGINT, signal_handler);
//     signal(SIGTERM, signal_handler);
//     signal(SIGCHLD, sigchld_handler);
//     signal(SIGPIPE, SIG_IGN);
    
//     /* Create socket */
//     int server_fd = socket(AF_INET, SOCK_STREAM, 0);
//     if (server_fd < 0) {
//         LOG_FATAL("Failed to create socket: %s", strerror(errno));
//         return 1;
//     }
    
//     /* Set socket options */
//     int opt_val = 1;
//     setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val, sizeof(opt_val));
    
//     /* Bind */
//     struct sockaddr_in server_addr;
//     memset(&server_addr, 0, sizeof(server_addr));
//     server_addr.sin_family = AF_INET;
//     server_addr.sin_addr.s_addr = INADDR_ANY;
//     server_addr.sin_port = htons(port);
    
//     if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
//         LOG_FATAL("Bind failed: %s", strerror(errno));
//         close(server_fd);
//         return 1;
//     }
    
//     /* Listen */
//     if (listen(server_fd, MAX_CLIENTS) < 0) {
//         LOG_FATAL("Listen failed: %s", strerror(errno));
//         close(server_fd);
//         return 1;
//     }
    
//     LOG_INFO("Server listening on port %d", port);
//     LOG_INFO("Ready to handle system info queries");
//     LOG_INFO("Press Ctrl+C to stop");
    
//     /* Main accept loop */
//     int client_count = 0;
//     while (server_running) {
//         struct sockaddr_in client_addr;
//         socklen_t addr_len = sizeof(client_addr);
        
//         int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addr_len);
        
//         if (client_fd < 0) {
//             if (errno == EINTR) continue;
//             LOG_ERROR("Accept failed: %s", strerror(errno));
//             continue;
//         }
        
//         client_count++;
//         LOG_INFO("Connection #%d from %s:%d",
//                  client_count,
//                  inet_ntoa(client_addr.sin_addr),
//                  ntohs(client_addr.sin_port));
        
//         /* Fork child */
//         pid_t pid = fork();
//         if (pid > 0) {
//             // 父進程：註冊 Worker
//             pm_add_worker(&g_pm, pid, &client_addr);
//         }

//         if (pid < 0) {
//             LOG_ERROR("Fork failed: %s", strerror(errno));
//             close(client_fd);
//             continue;
//         }
        
//         if (pid == 0) {
//             /* Child */
//             close(server_fd);
//             handle_client(client_fd, &client_addr);
//             exit(0);
//         }

       
        
//         /* Parent */
//         close(client_fd);
//         LOG_DEBUG("Forked child process %d", pid);
//     }
    
//     /* Cleanup */
//     LOG_INFO("Server shutting down...");
//     close(server_fd);
    
//     while (wait(NULL) > 0);

//     pm_kill_all(&g_pm);
//     pm_wait_all(&g_pm);

//     protocol_cleanup();
//     logger_cleanup();
    
//     LOG_INFO("Server stopped");
//     return 0;
// }
