#ifndef MESSAGE_H
#define MESSAGE_H

#include <sys/types.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "chat_node.h"

#define JOIN         1
#define LEAVE        2
#define NOTE         3
#define SHUTDOWN     4
#define SHUTDOWN_ALL 5
#define JOINING      6
#define LEFT         7
#define ERROR        8

// message type used by a client to check for pending messages
#define CHAT_POLL_REQUEST 100

#define NOTE_SIZE 64
#define MESSAGE_WIRE_SIZE 81

typedef char Note[NOTE_SIZE];

typedef struct
{
    unsigned char type;
    ChatNode chat_node;
    Note note;
} Message;

Message* message_new(int type, const ChatNode* chat_node_ptr, const char* note);
ssize_t    send_message(int socket, const Message* message_ptr);
ssize_t receive_message(int socket,       Message* message_ptr);

#endif
