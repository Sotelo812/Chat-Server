// prevents the header from being included more than once
#ifndef MAIN_H 
#define MAIN_H

// include necessary headers
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/wait.h>
#include <poll.h>
#include <time.h>
#include <sys/time.h>

// include the client handler header
#include "client_handler.h"

// maximum number of connections waiting to be accepted
#define NUM_CONNECTIONS 32

#endif