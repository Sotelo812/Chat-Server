#include "receiver_handler.h"
#include "main.h"
#include "text_color.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>

// this function now displays one message rather than handling a new connection
void display_message(const Message* message)
{
    switch (message->type)
    {
        case NOTE:
            printf("%s%s:%s %s\n",
                   NOTE_COLOR,
                   message->chat_node.name,
                   RESET_COLOR,
                   message->note);
            break;

        case JOINING:
            printf("%s%s joined chat%s\n",
                   JOINED_COLOR,
                   message->chat_node.name,
                   RESET_COLOR);
            break;

        case LEFT:
            printf("%s%s left chat%s\n",
                   LEFT_COLOR,
                   message->chat_node.name,
                   RESET_COLOR);
            break;

        case SHUTDOWN:
            printf("%s%s%s\n",
                   SHUTDOWN_COLOR,
                   message->note,
                   RESET_COLOR);
            break;

        case ERROR:
            printf("%s%s%s\n",
                   ERROR_COLOR,
                   message->note,
                   RESET_COLOR);
            break;

        default:
            fprintf(stderr,
                    "Unknown message type: %u\n",
                    (unsigned int)message->type);
            break;
    }


    fflush(stdout);
}

// thread that checks the server for any messages waiting for this client
void* receive_from_server(void* arg)
{
    ClientContext* context = arg;

    // create a polling request using the clients chat node information
    Message request = {0};
    request.type = CHAT_POLL_REQUEST;
    request.chat_node = context->chat_node_myself;

    // keep checking the server using a new socket for each poll
    while (atomic_load(&context->status) == CLIENT_RUNNING)
    {
        Message message;

        // send one polling request and close the socket after receiving a response
        int received = exchange_message(context, &request, &message);

        if (received == -1)
        {
            // stop the client if the server cannot be reached
            stop_client(context, CLIENT_FAILED);
            break;
        }

        // display a message if one was waiting in the clients queue
        if (received == 1)
        {
            display_message(&message);

            if (message.type == SHUTDOWN)
            {
                stop_client(context, CLIENT_STOPPED);
                break;
            }
        }
        else
        {
            // no messages are waiting, so wait before opening another connection
            struct timespec delay = { .tv_sec = 0, .tv_nsec = 500000000L };
            nanosleep(&delay, NULL);
        }
    }

    return NULL;
}
