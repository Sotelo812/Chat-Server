#include "message.h"
#include "music.h"


Message* message_new(int type, const ChatNode* chat_node_ptr, const char* note)
{
    Message* message_ptr = malloc(sizeof(*message_ptr));
    memset(message_ptr, 0, sizeof(*message_ptr));
    message_ptr->type = (unsigned char)type;
    message_ptr->chat_node = *chat_node_ptr;

    if (note)
    {
        // safe, formatted printing into a buffer
        snprintf(message_ptr->note, sizeof(message_ptr->note), "%s", note);
    }

    return message_ptr;
}


ssize_t receive_message(int socket, Message* message_ptr)
{
    unsigned char buffer[MESSAGE_WIRE_SIZE];
    
    ssize_t received = read_complete(socket, buffer, sizeof(buffer));

    // check error conditions
    if (received == 0) return 0;
    if (received == -1)return -1;
    if (received != (ssize_t)sizeof(buffer))
    {
        // a partial frame is unusable, so terminate and signal protocol error
        errno = EPROTO;
        return -1;
    }

    // set all Message content to zero
    memset(message_ptr, 0, sizeof(*message_ptr));
    
    // copy type
    message_ptr->type = buffer[0];
    
    // copy logical name
    memcpy(message_ptr->chat_node.name, buffer + 1, CHAT_NAME_SIZE);
    message_ptr->chat_node.name[CHAT_NAME_SIZE - 1] = '\0';
    
    // copy note, we assume there to be one for simplicity
    memcpy(message_ptr->note, buffer + 17, NOTE_SIZE);
    message_ptr->note[NOTE_SIZE - 1] = '\0';

    // return sizeof(Message) to match the success checks in the handlers
    return (ssize_t)sizeof(*message_ptr);
}


ssize_t send_message(int socket, const Message* message_ptr)
{
    unsigned char buffer[MESSAGE_WIRE_SIZE] = {0};
    buffer[0]     = message_ptr->type;
    size_t total = 0;
    ssize_t written;
    
    memcpy(buffer + 1,  message_ptr->chat_node.name, CHAT_NAME_SIZE);
    memcpy(buffer + 17, message_ptr->note, NOTE_SIZE);
    

    while (total < sizeof(buffer))
    {
        written = write(socket, buffer + total, sizeof(buffer) - total);

        if (written > 0)
        {
            total += (size_t)written;
        }
        else if (written == -1 && errno == EINTR)
        {
            continue;
        }
        else
        {
            // discard this connection after any incomplete send
            // retrying the entire message would corrupt the byte stream
            if (written == 0)
            {
                errno = EIO;
            }

            return -1;
        }
    }

    return (ssize_t)sizeof(*message_ptr);
}
