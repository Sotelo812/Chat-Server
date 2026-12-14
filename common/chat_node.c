#include "chat_node.h"
#include "music.h"

ChatNode* chat_node_new(const char* name)
{
    ChatNode* chat_node_ptr = malloc(sizeof(*chat_node_ptr));
    *chat_node_ptr = (ChatNode){0};

    snprintf(chat_node_ptr->name, sizeof(chat_node_ptr->name), "%s", name);

    return chat_node_ptr;
}