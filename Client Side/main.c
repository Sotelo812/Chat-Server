#include "main.h"
#include "sender_handler.h"
#include "receiver_handler.h"
#include "properties.h"
#include "text_color.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// stop the client without changing a shutdown status already set by a thread
void stop_client(ClientContext* context, int status)
{
    int expected = CLIENT_RUNNING;
    atomic_compare_exchange_strong(&context->status, &expected, status);
}

int main(int argc, char* argv[])
{
    // read the configuration from the supplied file or the default file
    const char* properties_file = "default.properties";
    if (argc == 2) properties_file = argv[1];

    Properties* properties     = property_read_properties(properties_file);
    const char* server_address = property_get_property(properties, "SERVER_ADDR");
    const char* server_port    = property_get_property(properties, "SERVER_PORT");
    const char* my_name        = property_get_property(properties, "MY_NAME");

    // check that the required properties are present
    if (!server_address || !*server_address || !server_port || !*server_port ||
        !my_name || !*my_name || strlen(my_name) >= CHAT_NAME_SIZE)
    {
        fprintf(stderr, "Invalid SERVER_ADDR, SERVER_PORT or MY_NAME (maximum 15 bytes)\n");
        property_free_properties(properties);
        return EXIT_FAILURE;
    }

    // ignore SIGPIPE
    signal(SIGPIPE, SIG_IGN);

    // prepare the client identity before establishing any connections
    ClientContext context = {0};
    atomic_init(&context.status, CLIENT_RUNNING);

    // init the selfreferring chat node
    ChatNode* chat_node_myself = chat_node_new(my_name);
    context.chat_node_myself = *chat_node_myself;
    free(chat_node_myself);

    // store the address and port instead of a permanent socket
    context.server_address = server_address;
    context.server_port = server_port;
    // keep properties allocated while both threads are using the strings

    printf("%sReady as %s%s\n",
           INFO_COLOR,
           context.chat_node_myself.name,
           RESET_COLOR);

    puts("Commands: JOIN, LEAVE, SHUTDOWN, SHUTDOWN ALL, or a note");
    fflush(stdout);

    // start the independent keyboard sender and server polling receiver
    pthread_t   sender_thread;
    pthread_t receiver_thread;

    if (pthread_create(&receiver_thread, NULL, receive_from_server, &context) ||
        pthread_create(&sender_thread, NULL, send_to_server, &context))
    {
        fprintf(stderr, "Error creating client thread\n");
        _Exit(EXIT_FAILURE);
    }

    // wait until the receiver reports shutdown or a lost connection
    pthread_join(receiver_thread, NULL);

    // finish terminal output before terminating the process
    fflush(stdout);
    fflush(stderr);

    int status = EXIT_SUCCESS;

    if (atomic_load(&context.status) == CLIENT_FAILED)
    {
        status = EXIT_FAILURE;
    }

    // terminate every thread and let the operating system close any remaining sockets
    // _Exit skips stdio cleanup, which could wait for fgets to release stdin
    // the operating system also releases the properties still used by the sender
    _Exit(status);
}
