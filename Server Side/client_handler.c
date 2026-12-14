// call to header
#include "client_handler.h"
#include "music.h"

// finds a registered client by name
// the shared client list must be locked before calling this function
static RegisteredClient* find_client(const ChatNode* node)
{
    // iterate through the linked list of registered clients
    for (RegisteredClient* current = clients; current; current = current->next)
    {
        // check if the clients name matches the name in the message
        if (strcmp(current->chat_node.name, node->name) == 0)
        {
            // return the registered client that was found
            return current;
        }
    }
    // return NULL since the client was not found
    return NULL;
}

// SHUTDOWN, ERROR
// creates a reply to a client to send after unlocking the shared list
static bool reply(Message* response, const ChatNode* node, int type,
                  const char* note)
{
    // copy the clients chat node information
    ChatNode identity = *node;
    // create a message using the clients chat node
    Message* message = message_new(type, &identity, note);
    // check if allocating the message failed
    if (message == NULL) return false;
    // copy the message into the response
    *response = *message;
    // free the allocated message
    free(message);
    // return true since a response was created
    return true;
}

// JOIN, NOTE
// send a message to the other clients in chat
// store the messages in their queues until they poll the server
static void broadcast(const Message* message, RegisteredClient* originator)
{
    // iterate through the linked list of registered clients
    for (RegisteredClient* current = clients; current; current = current->next)
    {
        // check if the client is not the sender
        if (current != originator)
        {
            // add the message to the clients outgoing queue
            message_queue_put(&current->outgoing, message);
        }
    }
}

// LEAVE, SHUTDOWN
// handles a client leaving the chat
// closing a temporary socket does not remove the client from chat
static void leave_chat(RegisteredClient* client)
{
    // check if the client has not joined chat
    if (client == NULL) return;

    // holds the message that the client has left
    Message message;
    // only notify other clients if the server is not shutting down
    if (!server_stopping && reply(&message, &client->chat_node, LEFT, NULL))
    {
        // notify the other clients that this client has left
        broadcast(&message, client);
    }

    // pointer used to find and remove the client from the list
    RegisteredClient** current = &clients;
    // iterate through the list until the client is found
    while (*current != NULL && *current != client)
    {
        // move to the next client in the list
        current = &(*current)->next;
    }
    // check if the client was found in the list
    if (*current == client)
    {
        // remove the client by pointing to the next client
        *current = client->next;
        // destroy the outgoing message queue
        message_queue_destroy(&client->outgoing);
        // free the allocated memory for the registered client
        free(client);
    }
}

// frees all registered clients after the request threads have finished
// the shared client list must be locked before calling this function
void destroy_registered_clients(void)
{
    // iterate through the list until there are no registered clients left
    while (clients != NULL)
    {
        // remove the client from chat
        leave_chat(clients);
    }
}

// handles the different types of messages from a client
// return true if a response should be sent to the client
// the shared client list must be locked while processing the message
static bool process_message(Message* message, Message* response)
{
    // check if the clients name is empty or missing a null terminator
    // assumes ChatNode.name is a fixed-size character array
    if (message->chat_node.name[0] == '\0' ||
        memchr(message->chat_node.name, '\0', sizeof(message->chat_node.name)) == NULL)
    {
        // return false since the clients name cannot be used in a reply
        return false;
    }

    // check if the server is shutting down
    if (server_stopping)
    {
        // notify the client that the server is shutting down
        return reply(response, &message->chat_node, SHUTDOWN, "Shutting down");
    }

    // find the registered client using the chat node in the message
    RegisteredClient* client = find_client(&message->chat_node);

    // check the type of message received
    switch (message->type)
    {
        case JOIN:
        {
            // check if the client has already joined chat
            if (client != NULL)
            {
                // send an error message if the client is already in chat
                return reply(response, &message->chat_node, ERROR,
                             "You have already joined chat");
            }

            // allocate memory for the registered client
            client = malloc(sizeof(*client));
            // check if allocating the client failed
            if (client == NULL)
            {
                return reply(response, &message->chat_node, ERROR,
                             "Unable to register client");
            }
            // store the chat node information from the join message
            client->chat_node = message->chat_node;
            // initialize the outgoing message queue
            message_queue_init(&client->outgoing);
            // point to the first registered client in the linked list
            client->next = clients;
            // add the new client to the front of the list
            clients = client;

            // change the message type to notify others of the new client
            message->type = JOINING;
            // send the joining message to the other clients
            broadcast(message, client);
            // return false since a successful JOIN does not need a direct response
            return false;
        }

        case LEAVE:
        {
            // check if the client has not joined chat
            if (client == NULL)
            {
                // send an error message since the client is not in chat
                return reply(response, &message->chat_node, ERROR,
                             "You have not joined chat");
            }
            // have the client leave chat
            leave_chat(client);
            // return false since a successful LEAVE does not need a direct response
            return false;
        }

        case NOTE:
        {
            // check if the client has not joined chat
            if (client == NULL)
            {
                // send an error message since the client is not in chat
                return reply(response, &message->chat_node, ERROR,
                             "You have not joined chat");
            }
            // use the chat node already stored for this client
            message->chat_node = client->chat_node;
            // send the note to the other clients in chat
            broadcast(message, client);
            // return false since a successful NOTE does not need a direct response
            return false;
        }

        case CHAT_POLL_REQUEST:
        {
            // check if the client has not joined chat or has already left
            // return false since there are no messages for an unregistered client
            if (client == NULL) return false;
            // get the first message from the queue without waiting
            // return false if the queue is empty so the socket can close
            return message_queue_try_get(&client->outgoing, response);
        }

        case SHUTDOWN:
        {
            // have the client leave chat
            leave_chat(client);
            // notify the client that the connection is shutting down
            return reply(response, &message->chat_node, SHUTDOWN, "Shutting down");
        }

        case SHUTDOWN_ALL:
        {
            // check if the client has not joined chat
            if (client == NULL)
            {
                // send an error message since the client is not in chat
                return reply(response, &message->chat_node, ERROR,
                             "You have not joined chat");
            }
            // mark the server as shutting down
            // other clients receive SHUTDOWN if they poll during the grace period
            server_stopping = true;
            return reply(response, &message->chat_node, SHUTDOWN, "Shutting down");
        }

        default:
        {
            // send an error message for an unknown request type
            return reply(response, &message->chat_node, ERROR, "Unknown request type");
        }
    }
}

// thread that handles incoming messages from a client
// only receive one request from each temporary connection
void* talk_to_client(void* arg)
{
    // cast the argument back to the client socket file descriptor
    int client_socket = (int)(intptr_t)arg;
    // holds the message received from the client
    Message message;
    // holds the response to be sent to the client
    Message response;
    // keeps track of whether a response needs to be sent
    bool has_response = false;

    // receive a message and store the number of bytes received
    ssize_t received = receive_message(client_socket, &message);
    // check if a full message was received
    if (received == (ssize_t)sizeof(Message))
    {
        // lock the mutex before processing the message
        pthread_mutex_lock(&mutex_chat_node_list);
        // process the message and check if a response needs to be sent
        has_response = process_message(&message, &response);
        // unlock the mutex after processing the message
        pthread_mutex_unlock(&mutex_chat_node_list);

        // try to send the response through the client socket if needed
        // do not hold the shared list mutex while sending the response
        if (has_response && send_message(client_socket, &response) == -1)
        {
            perror("send_message");
        }
    }

    // close the client socket
    // keep the registered client and outgoing message queue for the next request
    close(client_socket);

    // lock the mutex before updating the active client count
    pthread_mutex_lock(&mutex_chat_node_list);
    // decrease the number of active clients
    active_clients--;
    // signal that the temporary connection has finished
    pthread_cond_signal(&workers_finished);
    // unlock the mutex after updating the client count
    pthread_mutex_unlock(&mutex_chat_node_list);
    return NULL;
}
