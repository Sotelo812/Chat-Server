#include "sender_handler.h"
#include "main.h"
#include "music.h"
#include "receiver_handler.h"

#include <sys/time.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>


// establish a temporary connection for one message
// each thread uses its own socket and closes it before returning
int exchange_message(const ClientContext* context, const Message* request,
                     Message* response)
{
    int socket_to_server =
        connect_to_server(context->server_address, context->server_port);

    // check if establishing the connection failed
    if (socket_to_server == -1) return -1;

    // set timeouts so an unresponsive server does not keep a socket open indefinitely
    struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
    if (setsockopt(socket_to_server, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) == -1 ||
        setsockopt(socket_to_server, SOL_SOCKET, SO_SNDTIMEO,
                   &timeout, sizeof(timeout)) == -1)
    {
        perror("socket timeout");
        close(socket_to_server);
        return -1;
    }

    // send one complete request
    if (send_message(socket_to_server, request) != (ssize_t)sizeof(Message))
    {
        perror("send_message");
        close(socket_to_server);
        return -1;
    }

    // receive a response if the server has one
    ssize_t received = receive_message(socket_to_server, response);

    // check if receiving the response failed
    if (received != 0 && received != (ssize_t)sizeof(Message))
    {
        perror("receive_message");
        close(socket_to_server);
        return -1;
    }

    // close the temporary connection
    close(socket_to_server);

    // a normal close without a response is expected for several commands
    return received == 0 ? 0 : 1;
}


void* send_to_server(void* arg)
{
    ClientContext* context = (ClientContext*)arg;

    char input_line[1024];


    // read keyboard commands and send each one over a temporary connection
    while (atomic_load(&context->status) == CLIENT_RUNNING)
    {
        // read a line from the keyboard
        if (fgets(input_line, sizeof(input_line), stdin) == NULL)
        {
            // treat keyboard eof as a local shutdown request
            strcpy(input_line, "SHUTDOWN");
        }
        else if (strchr(input_line, '\n') == NULL)
        {
            // consume the rest of a long line so it cannot become another command
            int character; // got to be int, not char, to recognize EOF
            while ((character = getchar()) != '\n' && character != EOF);
        }

        // check if the receiver stopped the client while waiting for keyboard input
        if (atomic_load(&context->status) != CLIENT_RUNNING) return NULL;

        // replace \r or \n with ASCIIZ
        input_line[strcspn(input_line, "\r\n")] = '\0';


        // recognize the longer shutdown command before the shorter one
        // compare the entire command so a note beginning with JOIN is still a note
        int type;

        if (strcmp(input_line, "SHUTDOWN ALL") == 0)
        {
            type = SHUTDOWN_ALL;
        }
        else if (strcmp(input_line, "SHUTDOWN") == 0)
        {
            type = SHUTDOWN;
        }
        else if (strcmp(input_line, "JOIN") == 0)
        {
            type = JOIN;
        }
        else if (strcmp(input_line, "LEAVE") == 0)
        {
            type = LEAVE;
        }
        else // anything else is a note
        {
            if (input_line[0] == '\0') continue; // ignore an empty line
            type = NOTE;
        }


        // only a note carries the text entered by the user
        const char* note = NULL;
        if (type == NOTE) note = input_line;

        // ***********************************
        // send the message
        // ***********************************
        Message* message_ptr = message_new(type, &context->chat_node_myself, note);
        Message response;

        // send the request and receive its response using the same temporary socket
        int received = exchange_message(context, message_ptr, &response);
        free(message_ptr);

        if (received == -1)
        {
            // stop the receiver so main can terminate the client
            stop_client(context, CLIENT_FAILED);
            return NULL;
        }

        // display a direct response if the server sent one
        if (received == 1)
        {
            display_message(&response);

            // shutdown all can be rejected, so only stop on a shutdown response
            if (response.type == SHUTDOWN)
            {
                stop_client(context, CLIENT_STOPPED);
                return NULL;
            }
        }
        else if (type == SHUTDOWN || type == SHUTDOWN_ALL)
        {
            // shutdown requests should receive a response from the server
            fprintf(stderr, "Missing shutdown response\n");
            stop_client(context, CLIENT_FAILED);
            return NULL;
        }

        // a successful JOIN, NOTE or LEAVE normally has no direct response
    }

    return NULL;
}
