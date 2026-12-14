#ifndef CLIENT_MAIN_H
#define CLIENT_MAIN_H
#include "message.h"
#include <stdatomic.h>

// keeps track of whether the client should continue running
enum
{
    CLIENT_RUNNING,
    CLIENT_STOPPED,
    CLIENT_FAILED
};

typedef struct
{
    // holds the server address and port from the configuration
    const char* server_address;
    const char* server_port;
    // holds the clients chat node information
    ChatNode chat_node_myself;
    // protects the shutdown status shared by both threads
    atomic_int status;
} ClientContext;

// stop the client without overwriting an earlier shutdown status
void stop_client(ClientContext* context, int status);

// send one request and receive zero or one response using a temporary socket
// returns 1 for a response, 0 for a normal close, or -1 for an error
int exchange_message(const ClientContext* context, const Message* request,
                     Message* response);

#endif
