#ifndef CHAT_NODE_H
#define CHAT_NODE_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>


#define CHAT_NAME_SIZE 16

typedef struct
{
    char name[CHAT_NAME_SIZE];
} ChatNode;

// function prototype declarations
ChatNode*  chat_node_new(const char* name);

#endif