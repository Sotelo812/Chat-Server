// call to header
#include "main.h"
#include "properties.h"
#include "music.h"

// List of registered chat clients (no open sockets stored here)
RegisteredClient* clients = NULL;

// Protect the shared client list
pthread_mutex_t mutex_chat_node_list =
    PTHREAD_MUTEX_INITIALIZER;

// Number of active temporary connections
unsigned int active_clients = 0;

// Server shutdown flag
bool server_stopping = false;

// Signals when a temporary connection has finished
pthread_cond_t workers_finished = PTHREAD_COND_INITIALIZER;
// IPv4 -> AF_INET or IPv6 -> AF_INET6
void *get_in_addr(struct sockaddr *sa)
{
    // check if the address is IPv4
    if (sa->sa_family == AF_INET) 
    {
        // casts the generic sockaddr pointer into an IPv4-specific structure
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }

    // otherwise, it must be IPv6
    else if (sa->sa_family == AF_INET6)
    {
        // casts the generic sockaddr pointer into an IPv6-specific structure
        return &(((struct sockaddr_in6 *)sa)->sin6_addr);
    }

    // if neither IPv4 nor IPv6, unsuported, return NULL
    return NULL;
}

int main(int argc, char* argv[])
{
    // protects from trying to send to disconectted clients
    signal(SIGPIPE, SIG_IGN);

    // read the server configuration
    const char* properties_file = "default.properties";
    if (argc == 2) properties_file = argv[1];

    Properties* properties = property_read_properties(properties_file);
    // check if reading the properties file failed
    if (properties == NULL) return EXIT_FAILURE;
    // stores the server port as a string for getaddrinfo
    const char* server_port = property_get_property(properties, "SERVER_PORT");
    // check if the server port is missing from the properties file
    if (server_port == NULL)
    {
        fprintf(stderr, "SERVER_PORT is missing\n");
        property_free_properties(properties);
        return EXIT_FAILURE;
    }

    // server and client file descriptor
    int sockfd, new_fd;
    // struct holds client address information
    struct sockaddr_storage their_addr; 
    // stores the size of the client address structure
    socklen_t sin_size;

    // will store address information
    struct addrinfo hints;
    // holds the linked list of possible address info
    struct addrinfo *servinfo;
    // used to iterate through the linked list
    struct addrinfo *p;
    
    // structure for hints to getaddrinfo
    int yes = 1;
    // result of getaddrinfo if fails
    int rv;

    // initialize all to zero in hints structure for getaddrinfo
    memset(&hints, 0, sizeof hints);
    
    hints.ai_family   = AF_INET;     // tells what IP version to use (IPv4)
    hints.ai_socktype = SOCK_STREAM; // tells what type of socket to use (TCP)
    hints.ai_flags    = AI_PASSIVE;  // tells getaddrinfo the address is for a server

    // trying to make the server socket
        // uses hints to generate the server address information
    rv = getaddrinfo(NULL, server_port, &hints, &servinfo);
    // free the properties since the server address information has been generated
    property_free_properties(properties);
    if (rv != 0) 
    {
        // if not successful, print an error message
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        // return fail
        return 1;
    }

    // iterates the linked list of address, trying to create a socket1 and bind them
    for (p = servinfo; p != NULL; p = p->ai_next)
    {
        // create a socket using the current address information
        if ((sockfd = socket(p->ai_family, 
            p->ai_socktype, 
            p->ai_protocol)) == -1) 
        {
            // if socket creation fails, print an error
            perror("server: socket");
            // continue to the next address in the list
            continue;
        }

        // configure the socket to allow address reuse
        if (setsockopt(sockfd, 
            SOL_SOCKET, 
            SO_REUSEADDR, 
            &yes, 
            sizeof(int)) == -1) 
        {
            // if setting socket options fails, print an error
            perror("setsockopt");
            // exit the program since we cannot set up the socket
            close(sockfd);
            freeaddrinfo(servinfo);
            exit(1);
        }

        // associates the socket with a local network address and port
        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) 
        {
            // if binding fails close the socket
            close(sockfd);
            // print an error message for the binding failure
            perror("server: bind");
            // continue to the next address in the list
            continue;
        }

        // the socket has been successfully bound
        break;
    }

    // if we exit the loop without successfully binding, print an error and exit
        // reached end of linked list
    if (p == NULL) 
    {
        // print an error message indicating that binding failed
        fprintf(stderr, "server: failed to bind\n");
        // free the allocated memory for the address information
        freeaddrinfo(servinfo);
        // exit the program since binding failed
        exit(1);
    }

    // free the allocated memory for the address information since we are done with it
        // is bouned successfully
    freeaddrinfo(servinfo); 

    // start listening for incoming connections
    if (listen(sockfd, NUM_CONNECTIONS) == -1) 
    {
        // if listening fails, print an error
        perror("listen");
        // exit the program since listening failed
        exit(1);
    }

    // debug print that server is waiting
    printf("server: waiting for connections...\n");

    // allow clients a short period to poll for the shutdown notice
    struct timespec stopping_since = {0};
    // keeps track of whether the shutdown timer has started
    bool shutdown_started = false;
    // stores the exit status of the server
    int status = EXIT_SUCCESS;

    while (1)
    {
        // lock the mutex before checking the server shutdown flag
        pthread_mutex_lock(&mutex_chat_node_list);
        bool stopping = server_stopping;
        // unlock the mutex since we are done checking the flag
        pthread_mutex_unlock(&mutex_chat_node_list);

        // check if the server is shutting down
        if (stopping)
        {
            // stores the current monotonic time
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            // check if the shutdown timer has not started
            if (!shutdown_started)
            {
                stopping_since = now;
                shutdown_started = true;
            }
            // calculate how much time has passed since shutdown started
            double elapsed = (now.tv_sec - stopping_since.tv_sec) +
                (now.tv_nsec - stopping_since.tv_nsec) / 1000000000.0;
            // stop accepting new requests after five seconds
            if (elapsed >= 5.0) break;
        }

        // check the listening socket periodically so shutdown can finish
        struct pollfd listening = { .fd = sockfd, .events = POLLIN };
        // wait up to 250 milliseconds for an incoming connection
        int ready = poll(&listening, 1, 250);
        // check if polling the listening socket failed
        if (ready < 0)
        {
            if (errno == EINTR) continue;
            perror("poll");
            status = EXIT_FAILURE;
            break;
        }
        // continue checking if no connections are ready
        if (ready == 0) continue;
        // check if the listening socket did not report an incoming connection
        if (!(listening.revents & POLLIN))
        {
            status = EXIT_FAILURE;
            break;
        }

        // stores the size of the client address structure
        sin_size = sizeof their_addr;
        // Wait for a client connection
        new_fd = accept(sockfd, (struct sockaddr *)&their_addr, &sin_size);
        // check if accepting the client connection failed
        if (new_fd == -1)
        {
            if (errno != EINTR) perror("accept");
            continue;
        }

        // set a timeout so a client that sends nothing does not keep a thread waiting
        struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
        if (setsockopt(new_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == -1 ||
            setsockopt(new_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) == -1)
        {
            perror("socket timeout");
            close(new_fd);
            continue;
        }

        // lock the mutex before updating the active client count
        pthread_mutex_lock(&mutex_chat_node_list);
        // increase the number of active clients before creating the thread
        active_clients++;
        // unlock the mutex after updating the client count
        pthread_mutex_unlock(&mutex_chat_node_list);

        // Create a thread to handle the client request
        pthread_t thread;
        int error = pthread_create(&thread, NULL, talk_to_client,
                                   (void *)(intptr_t)new_fd);
        // check if creating the client thread failed
        if (error != 0)
        {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            close(new_fd);
            pthread_mutex_lock(&mutex_chat_node_list);
            // decrease the active client count since the thread was not created
            active_clients--;
            pthread_mutex_unlock(&mutex_chat_node_list);
            continue;
        }
        // detach the thread so its resources are released when it finishes
        pthread_detach(thread);
    }

    // close the server listening socket
    close(sockfd);
    // lock the mutex before checking and updating the server state
    pthread_mutex_lock(&mutex_chat_node_list);
    // mark the server as shutting down
    server_stopping = true;
    // wait while there are still active temporary connections
    while (active_clients != 0)
    {
        // wait for a client thread to finish
        pthread_cond_wait(&workers_finished, &mutex_chat_node_list);
    }
    // free all registered clients and their outgoing message queues
    destroy_registered_clients();
    // unlock the mutex since we are done with the shared list
    pthread_mutex_unlock(&mutex_chat_node_list);

    puts("Server shut down");
    return status;
}
