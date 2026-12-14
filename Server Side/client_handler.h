// prevents the header from being included more than once
#ifndef CLIENT_HANDLER_H
#define CLIENT_HANDLER_H

// include necessary headers
#include <pthread.h>
#include <stdbool.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

// include the chat node and message headers
#include "chat_node.h"
#include "message_queue.h"

// message type used by a client to check for pending messages
// temporary value, must match the client and not conflict with message.h
#define CHAT_POLL_REQUEST 100

// struct holds information for a registered chat client
typedef struct registered_client
{
    // holds the clients chat node information
    ChatNode chat_node;
    // holds messages waiting to be sent to the client
    MessageQueue outgoing;
    // points to the next client in the linked list
    struct registered_client* next;
} RegisteredClient;

// mutex protects the shared client list and server state
extern pthread_mutex_t mutex_chat_node_list;
// holds the linked list of registered clients
extern RegisteredClient* clients;
// keeps track of the number of active temporary connections
extern unsigned int active_clients;
// keeps track of whether the server is shutting down
extern bool server_stopping;
// signals main when a request handler finishes
extern pthread_cond_t workers_finished;

// handles incoming messages from a client
void* talk_to_client(void* arg);
// frees registered clients after all request threads finish
void destroy_registered_clients(void);

#endif
