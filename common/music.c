#include "music.h"

ssize_t read_complete(int socket, void* buffer, size_t size)
{
    size_t total = 0;
    char* buffer_ptr = buffer;

    while (total < size)
    {
        // recv may return early even with MSG_WAITALL, so retain the loop
        ssize_t received = recv(socket, buffer_ptr + total, size - total, MSG_WAITALL);

        if (received > 0)
        {
            total += (size_t)received;
        }
        else if (received == 0)
        {
            // an orderly shutdown may leave a partial message in the buffer
            return (ssize_t)total;
        }
        else if (errno != EINTR)
        {
            // a reset, invalid descriptor, or another receive error occurred
            // the caller must discard any incomplete message
            return -1;
        }
    }

    return (ssize_t)total;
}


bool starts_with(const char* string, const char* prefix)
{
    return strncmp(string, prefix, strlen(prefix)) == 0;
}


int connect_to_server(const char* server_address, const char* server_port)
{
    struct addrinfo hints = {0};
    struct addrinfo* server_info = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    int error = getaddrinfo(server_address, server_port, &hints, &server_info);

    if (error != 0)
    {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(error));

        return -1;
    }

    int socket_to_server = socket(server_info->ai_family,
                                  server_info->ai_socktype,
                                  server_info->ai_protocol);

    if (socket_to_server == -1)
    {
        perror("socket");
        freeaddrinfo(server_info);

        return -1;
    }

    if (connect(socket_to_server, server_info->ai_addr, server_info->ai_addrlen) == -1)
    {
        perror("connect");
        close(socket_to_server);
        freeaddrinfo(server_info);

        return -1;
    }

    freeaddrinfo(server_info);

    return socket_to_server;
}
