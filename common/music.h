#ifndef MUSIC_H
#define MUSIC_H

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

ssize_t read_complete(int socket, void* buffer, size_t size);
bool    starts_with(const char* string, const char* prefix);
int     connect_to_server(const char* server_address, const char* server_port);

#endif
