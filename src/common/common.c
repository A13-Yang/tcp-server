#include "common.h"

/* Print error message with errno */
void print_error(const char *msg) {
    fprintf(stderr, "[ERROR] %s: %s\n", msg, strerror(errno));
}

/* Send a message through socket */
int send_message(int sockfd, int type, const char *data) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    
    msg.type = type;
    if (data) {
        strncpy(msg.data, data, BUFFER_SIZE - 1);
    }
    
    ssize_t sent = send(sockfd, &msg, sizeof(Message), 0);
    if (sent != sizeof(Message)) {
        print_error("send failed");
        return -1;
    }
    
    printf("[INFO] Sent message (type=%d): %s\n", type, msg.data);
    return 0;
}

/* Receive a message from socket */
int recv_message(int sockfd, Message *msg) {
    if (!msg) return -1;
    
    memset(msg, 0, sizeof(Message));
    
    ssize_t received = recv(sockfd, msg, sizeof(Message), 0);
    if (received == 0) {
        printf("[INFO] Connection closed by peer\n");
        return 0;
    }
    
    if (received != sizeof(Message)) {
        print_error("recv failed");
        return -1;
    }
    
    printf("[INFO] Received message (type=%d): %s\n", msg->type, msg->data);
    return received;
}