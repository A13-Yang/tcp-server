#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

/* Configuration */
#define DEFAULT_PORT 8888
#define BUFFER_SIZE 1024
#define MAX_CLIENTS 10

/* Message Types */
#define MSG_HELLO 1
#define MSG_DATA 2
#define MSG_BYE 3

/* Simple Message Structure */
typedef struct {
    int type;
    char data[BUFFER_SIZE];
} Message;

/* Utility Functions */
void print_error(const char *msg);
int send_message(int sockfd, int type, const char *data);
int recv_message(int sockfd, Message *msg);

#endif /* COMMON_H */