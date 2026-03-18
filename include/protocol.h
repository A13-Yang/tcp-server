#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <sys/types.h>

/* Protocol Version */
#define PROTOCOL_VERSION 1

/* Protocol Constants */
#define MAX_PAYLOAD_SIZE 4096

/* Message Types */
typedef enum {
    MSG_TYPE_HANDSHAKE = 0x01,
    MSG_TYPE_REQUEST = 0x02,
    MSG_TYPE_RESPONSE = 0x03,
    MSG_TYPE_ERROR = 0x04,
    MSG_TYPE_HEARTBEAT = 0x05,
    MSG_TYPE_DISCONNECT = 0x06
} MessageType;

/* Request Types */
typedef enum {
    REQ_ECHO = 0x10,
    REQ_HELLO = 0x11,
    REQ_SYSTEM_INFO = 0x12,
    REQ_CPU_USAGE = 0x13,
    REQ_MEMORY_INFO = 0x14,
    REQ_DISK_INFO = 0x15
} RequestType;

/* Error Codes */
typedef enum {
    ERR_NONE = 0,
    ERR_INVALID_VERSION = 1,
    ERR_INVALID_CHECKSUM = 2,
    ERR_INVALID_LENGTH = 3,
    ERR_UNKNOWN_TYPE = 4
} ErrorCode;

/* Protocol Header (16 bytes) */
typedef struct __attribute__((packed)) {
    uint8_t version;          // Protocol version
    uint8_t msg_type;         // Message type
    uint16_t flags;           // Flags (reserved)
    uint32_t sequence_id;     // Message sequence number
    uint32_t payload_length;  // Payload length in bytes
    uint32_t checksum;        // Checksum of payload
} ProtocolHeader;

/* Protocol Functions */
int protocol_init(void);
void protocol_cleanup(void);

/* Header Operations */
int protocol_create_header(ProtocolHeader *header, MessageType type, 
                          uint32_t seq_id, uint32_t payload_len);
int protocol_validate_header(const ProtocolHeader *header);

/* Checksum */
uint32_t protocol_calculate_checksum(const void *data, size_t len);

/* Send/Receive */
int protocol_send_message(int sockfd, const ProtocolHeader *header, 
                         const void *payload);
int protocol_recv_message(int sockfd, ProtocolHeader *header, 
                         void *payload, size_t max_payload_size);

/* Utility */
const char* protocol_type_to_string(MessageType type);
const char* protocol_error_to_string(ErrorCode code);

#endif /* PROTOCOL_H */