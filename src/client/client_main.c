#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <getopt.h>
#include "protocol.h"
#include "logger.h"
#include "common.h"
#include "connection_manager.h"


static uint32_t g_sequence_id = 0;
ConnectionManager g_cm;


void print_menu() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║    TCP Client - System Monitor        ║\n");
    printf("╠════════════════════════════════════════╣\n");
    printf("║  1. Query System Information           ║\n");
    printf("║  2. Query CPU Usage                    ║\n");
    printf("║  3. Query Memory Information           ║\n");
    printf("║  4. Query Disk Information             ║\n");
    printf("║  5. Send Echo Message                  ║\n");
    printf("║  6. Send Heartbeat                     ║\n");
    printf("║  0. Disconnect and Exit                ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\nChoice: ");
    fflush(stdout);
}

int send_request(int sockfd, uint8_t req_type, const char *extra_data) {
    char payload[MAX_PAYLOAD_SIZE];
    memset(payload, 0, sizeof(payload));
    
    /* First byte is request type */
    payload[0] = req_type;
    
    /* Copy extra data if provided */
    if (extra_data) {
        strncpy(payload + 1, extra_data, sizeof(payload) - 2);
    }
    
    size_t payload_len = strlen(payload) + 1;
    
    ProtocolHeader header;
    protocol_create_header(&header, MSG_TYPE_REQUEST, g_sequence_id++, payload_len);
    
    if (protocol_send_message(sockfd, &header, payload) < 0) {
        LOG_ERROR("Failed to send request");
        return -1;
    }
    
    LOG_DEBUG("Sent request type 0x%02X", req_type);
    return 0;
}

int receive_response(int sockfd, char *response, size_t max_size) {
    ProtocolHeader header;
    
    int ret = protocol_recv_message(sockfd, &header, response, max_size);
    
    if (ret <= 0) {
        LOG_ERROR("Failed to receive response");
        return -1;
    }
    
    if (header.msg_type == MSG_TYPE_ERROR) {
        printf("\n[ERROR] %s\n", response);
        return -1;
    }
    
    if (header.msg_type != MSG_TYPE_RESPONSE) {
        LOG_WARN("Unexpected message type: %d", header.msg_type);
        return -1;
    }
    
    return 0;
}

void print_response(const char *response) {
    printf("\n%s\n", response);
}

void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS] <host> <port>\n", prog);
    printf("\nOptions:\n");
    printf("  -l, --log-level N    Log level 0-5 (default: 2=INFO)\n");
    printf("  -f, --log-file PATH  Log to file\n");
    printf("  -h, --help           Show this help\n");
    printf("\nExamples:\n");
    printf("  %s localhost %d       # Connect to localhost\n", prog, DEFAULT_PORT);
    printf("  %s -l 1 localhost %d  # Debug mode\n", prog, DEFAULT_PORT);
}

int main(int argc, char *argv[]) {
    char *host = "localhost";
    int port = DEFAULT_PORT;
    LogLevel log_level = LOG_LEVEL_INFO;
    char log_file[256] = {0};
    
    /* Parse options */
    static struct option long_options[] = {
        {"log-level", required_argument, 0, 'l'},
        {"log-file", required_argument, 0, 'f'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };
    
    int opt;
    while ((opt = getopt_long(argc, argv, "l:f:h", long_options, NULL)) != -1) {
        switch (opt) {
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
    
    /* Parse host and port */
    if (optind < argc) {
        host = argv[optind++];
    }
    if (optind < argc) {
        port = atoi(argv[optind]);
    }
    /*Initialize Connection Manager*/
    cm_init(&g_cm, MAX_CONNECTIONS);

    /* Initialize logger */
    logger_init(log_file[0] ? log_file : NULL, log_level);
    
    LOG_INFO("========================================");
    LOG_INFO("TCP Client - Phase 3");
    LOG_INFO("========================================");
    LOG_INFO("Server: %s:%d", host, port);
    LOG_INFO("Features: System Info Queries");
    LOG_INFO("========================================");
    
    /* Initialize protocol */
    protocol_init();
    
    /* Create socket */
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        LOG_FATAL("Failed to create socket");
        return 1;
    }
    
    /* Resolve hostname */
    struct hostent *server = gethostbyname(host);
    if (!server) {
        LOG_FATAL("Failed to resolve hostname: %s", host);
        close(sockfd);
        return 1;
    }
    
    /* Setup server address */
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    memcpy(&server_addr.sin_addr.s_addr, server->h_addr_list[0], server->h_length);
    server_addr.sin_port = htons(port);
    
    /* Connect */
    LOG_INFO("Connecting to server...");
    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        LOG_FATAL("Connection failed: %s", strerror(errno));
        close(sockfd);
        return 1;
    }
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║   Connected to Server Successfully!   ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    LOG_INFO("Connected successfully!");
    
    /* Receive handshake */
    ProtocolHeader header;
    char response[MAX_PAYLOAD_SIZE];
    
    if (protocol_recv_message(sockfd, &header, response, sizeof(response)) > 0) {
        if (header.msg_type == MSG_TYPE_HANDSHAKE) {
            LOG_INFO("Handshake received");
        }
    }
    
    /* Main interaction loop */
    int running = 1;
    while (running) {
        print_menu();
        
        int choice;
        if (scanf("%d", &choice) != 1) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF);
            printf("[ERROR] Invalid input\n");
            continue;
        }
        
        int c;
        while ((c = getchar()) != '\n' && c != EOF);
        
        memset(response, 0, sizeof(response));
        
        switch (choice) {
            case 1: {
                /* System Info */
                LOG_INFO("Requesting system information...");
                if (send_request(sockfd, REQ_SYSTEM_INFO, NULL) == 0) {
                    if (receive_response(sockfd, response, sizeof(response)) == 0) {
                        print_response(response);
                    }
                }
                break;
            }
            
            case 2: {
                /* CPU Usage */
                LOG_INFO("Requesting CPU usage...");
                if (send_request(sockfd, REQ_CPU_USAGE, NULL) == 0) {
                    if (receive_response(sockfd, response, sizeof(response)) == 0) {
                        print_response(response);
                    }
                }
                break;
            }
            
            case 3: {
                /* Memory Info */
                LOG_INFO("Requesting memory information...");
                if (send_request(sockfd, REQ_MEMORY_INFO, NULL) == 0) {
                    if (receive_response(sockfd, response, sizeof(response)) == 0) {
                        print_response(response);
                    }
                }
                break;
            }
            
            case 4: {
                /* Disk Info */
                LOG_INFO("Requesting disk information...");
                if (send_request(sockfd, REQ_DISK_INFO, NULL) == 0) {
                    if (receive_response(sockfd, response, sizeof(response)) == 0) {
                        print_response(response);
                    }
                }
                break;
            }
            
            case 5: {
                /* Echo */
                char msg[256];
                printf("Enter message to echo: ");
                fflush(stdout);
                
                if (fgets(msg, sizeof(msg), stdin)) {
                    msg[strcspn(msg, "\n")] = 0;
                    
                    LOG_INFO("Sending echo request...");
                    if (send_request(sockfd, REQ_ECHO, msg) == 0) {
                        if (receive_response(sockfd, response, sizeof(response)) == 0) {
                            printf("\n[SERVER] %s\n", response);
                        }
                    }
                }
                break;
            }
            
            case 6: {
                /* Heartbeat */
                LOG_INFO("Sending heartbeat...");
                protocol_create_header(&header, MSG_TYPE_HEARTBEAT, g_sequence_id++, 0);
                if (protocol_send_message(sockfd, &header, NULL) == 0) {
                    if (protocol_recv_message(sockfd, &header, NULL, 0) >= 0) {
                        printf("\n[SERVER] Heartbeat acknowledged ✓\n");
                    }
                }
                break;
            }
            
            case 0: {
                /* Disconnect */
                LOG_INFO("Disconnecting...");
                protocol_create_header(&header, MSG_TYPE_DISCONNECT, g_sequence_id++, 0);
                protocol_send_message(sockfd, &header, NULL);
                protocol_recv_message(sockfd, &header, NULL, 0);
                running = 0;
                break;
            }
            
            default:
                printf("[ERROR] Invalid choice\n");
                break;
        }
    }
    
    /* Cleanup */
    close(sockfd);
    protocol_cleanup();
    logger_cleanup();
    cm_cleanup(&g_cm);
    
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║         Disconnected from Server      ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    LOG_INFO("Client stopped");
    return 0;
}