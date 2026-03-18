#include "protocol.h"
#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>  // for send(), recv()
#include <unistd.h>      // for close()

int protocol_init(void) {
    LOG_DEBUG("Protocol initialized (version %d)", PROTOCOL_VERSION);
    return 0;
}

void protocol_cleanup(void) {
    LOG_DEBUG("Protocol cleanup");
}

/* Calculate simple checksum (sum of all bytes) */
uint32_t protocol_calculate_checksum(const void *data, size_t len) {
    uint32_t sum = 0;
    const uint8_t *ptr = (const uint8_t*)data;
    
    for (size_t i = 0; i < len; i++) {
        sum += ptr[i];
    }
    
    return sum;
}

/* Create protocol header */
int protocol_create_header(ProtocolHeader *header, MessageType type,
                          uint32_t seq_id, uint32_t payload_len) {
    if (!header) {
        LOG_ERROR("Invalid header pointer");
        return -1;
    }
    
    if (payload_len > MAX_PAYLOAD_SIZE) {
        LOG_ERROR("Payload too large: %u (max: %d)", payload_len, MAX_PAYLOAD_SIZE);
        return -1;
    }
    
    memset(header, 0, sizeof(ProtocolHeader));
    header->version = PROTOCOL_VERSION;
    header->msg_type = type;
    header->flags = 0;
    header->sequence_id = seq_id;
    header->payload_length = payload_len;
    header->checksum = 0; // Will be set when sending
    
    LOG_TRACE("Created header: type=%d, seq=%u, len=%u", 
              type, seq_id, payload_len);
    
    return 0;
}

/* Validate protocol header */
int protocol_validate_header(const ProtocolHeader *header) {
    if (!header) {
        LOG_ERROR("Invalid header pointer");
        return -1;
    }
    
    /* Check version */
    if (header->version != PROTOCOL_VERSION) {
        LOG_ERROR("Invalid protocol version: %d (expected %d)", 
                 header->version, PROTOCOL_VERSION);
        return ERR_INVALID_VERSION;
    }
    
    /* Check payload length */
    if (header->payload_length > MAX_PAYLOAD_SIZE) {
        LOG_ERROR("Payload too large: %u (max: %d)", 
                 header->payload_length, MAX_PAYLOAD_SIZE);
        return ERR_INVALID_LENGTH;
    }
    
    LOG_TRACE("Header validated: type=%d, seq=%u, len=%u", 
              header->msg_type, header->sequence_id, header->payload_length);
    
    return 0;
}

/* Send message with protocol header */
int protocol_send_message(int sockfd, const ProtocolHeader *header,
                         const void *payload) {
    if (sockfd < 0 || !header) {
        LOG_ERROR("Invalid parameters");
        return -1;
    }
    
    /* Create header copy to set checksum */
    ProtocolHeader hdr;
    memcpy(&hdr, header, sizeof(ProtocolHeader));
    
    /* Calculate checksum if payload exists */
    if (hdr.payload_length > 0 && payload) {
        hdr.checksum = protocol_calculate_checksum(payload, hdr.payload_length);
        LOG_TRACE("Calculated checksum: 0x%08X", hdr.checksum);
    }
    
    /* Send header */
    ssize_t sent = send(sockfd, &hdr, sizeof(ProtocolHeader), 0);
    if (sent != sizeof(ProtocolHeader)) {
        LOG_ERROR("Failed to send header: %s", strerror(errno));
        return -1;
    }
    
    LOG_DEBUG("Sent header: type=%s, seq=%u, len=%u", 
              protocol_type_to_string(hdr.msg_type), 
              hdr.sequence_id, hdr.payload_length);
    
    /* Send payload if exists */
    if (hdr.payload_length > 0 && payload) {
        sent = send(sockfd, payload, hdr.payload_length, 0);
        if (sent != hdr.payload_length) {
            LOG_ERROR("Failed to send payload: %s", strerror(errno));
            return -1;
        }
        LOG_TRACE("Sent %u bytes payload", hdr.payload_length);
    }
    
    return 0;
}

/* Receive message with protocol header */
int protocol_recv_message(int sockfd, ProtocolHeader *header,
                         void *payload, size_t max_payload_size) {
    if (sockfd < 0 || !header) {
        LOG_ERROR("Invalid parameters");
        return -1;
    }
    
    /* Receive header */
    ssize_t received = recv(sockfd, header, sizeof(ProtocolHeader), 0);
    
    if (received == 0) {
        LOG_INFO("Connection closed by peer");
        return 0;
    }
    
    if (received != sizeof(ProtocolHeader)) {
        LOG_ERROR("Failed to receive header: %s", strerror(errno));
        return -1;
    }
    
    LOG_DEBUG("Received header: type=%s, seq=%u, len=%u", 
              protocol_type_to_string(header->msg_type),
              header->sequence_id, header->payload_length);
    
    /* Validate header */
    int valid = protocol_validate_header(header);
    if (valid != 0) {
        LOG_ERROR("Header validation failed: %d", valid);
        return -1;
    }
    
    /* Receive payload if exists */
    if (header->payload_length > 0) {
        if (!payload || max_payload_size < header->payload_length) {
            LOG_ERROR("Insufficient buffer for payload");
            return -1;
        }
        
        received = recv(sockfd, payload, header->payload_length, 0);
        if (received != header->payload_length) {
            LOG_ERROR("Failed to receive payload: %s", strerror(errno));
            return -1;
        }
        
        LOG_TRACE("Received %u bytes payload", header->payload_length);
        
        /* Verify checksum */
        uint32_t calculated = protocol_calculate_checksum(payload, 
                                                         header->payload_length);
        if (calculated != header->checksum) {
            LOG_ERROR("Checksum mismatch: expected 0x%08X, got 0x%08X",
                     header->checksum, calculated);
            return ERR_INVALID_CHECKSUM;
        }
        
        LOG_TRACE("Checksum verified: 0x%08X", calculated);
    }
    
    return header->payload_length;
}

/* Convert message type to string */
const char* protocol_type_to_string(MessageType type) {
    switch (type) {
        case MSG_TYPE_HANDSHAKE: return "HANDSHAKE";
        case MSG_TYPE_REQUEST: return "REQUEST";
        case MSG_TYPE_RESPONSE: return "RESPONSE";
        case MSG_TYPE_ERROR: return "ERROR";
        case MSG_TYPE_HEARTBEAT: return "HEARTBEAT";
        case MSG_TYPE_DISCONNECT: return "DISCONNECT";
        default: return "UNKNOWN";
    }
}

/* Convert error code to string */
const char* protocol_error_to_string(ErrorCode code) {
    switch (code) {
        case ERR_NONE: return "No error";
        case ERR_INVALID_VERSION: return "Invalid protocol version";
        case ERR_INVALID_CHECKSUM: return "Invalid checksum";
        case ERR_INVALID_LENGTH: return "Invalid length";
        case ERR_UNKNOWN_TYPE: return "Unknown message type";
        default: return "Unknown error";
    }
}