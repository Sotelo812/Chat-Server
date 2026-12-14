#include "properties.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// remove spaces and newlines around a key or value
static char* trim(char* text)
{
    while (isspace((unsigned char)*text))
    {
        text++;
    }

    char* end = text + strlen(text);

    while (end > text && isspace((unsigned char)end[-1]))
    {
        *--end = '\0';
    }

    return text;
}


// an empty list consists of one trailing empty sentinel
Properties* property_list_new(void)
{
    Properties* properties = malloc(sizeof(*properties));
    properties->first = malloc(sizeof(*properties->first));
    properties->first->next = NULL;
    properties->last = properties->first;

    return properties;
}


Property* property_new(const char* key, const char* value)
{
    Property* property = malloc(sizeof(*property));

    // keep separate strings because the file-reading buffer is reused
    property->key = malloc(strlen(key) + 1);
    property->value = malloc(strlen(value) + 1);
    strcpy(property->key, key);
    strcpy(property->value, value);

    return property;
}


void property_list_add_property(Properties* properties, Property* property)
{
    // fill the old sentinel and append a new empty one
    properties->last->property = *property;
    properties->last->next = malloc(sizeof(*properties->last));
    properties->last = properties->last->next;
    properties->last->next = NULL;
}


const char* property_get_property(const Properties* properties, const char* key)
{
    PropertyListElement* current = properties->first;

    while (current->next)
    {
        if (strcmp(current->property.key, key) == 0)
        {
            return current->property.value;
        }

        current = current->next;
    }

    return NULL;
}


Properties* property_read_properties(const char* properties_file_string)
{
    FILE* properties_file = fopen(properties_file_string, "r");

    if (properties_file == NULL)
    {
        perror(properties_file_string);
        exit(EXIT_FAILURE);
    }

    Properties* properties = property_list_new();
    char line[512];

    while (fgets(line, sizeof(line), properties_file))
    {
        char* key = trim(line);

        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        // assume each property is written as key = value
        // split the line at the equals sign and trim the two parts
        char* equal = strchr(key, '=');
        // check if the line is missing an equals sign
        if (equal == NULL)
        {
            fprintf(stderr, "Invalid property: %s\n", key);
            property_free_properties(properties);
            fclose(properties_file);
            exit(EXIT_FAILURE);
        }
        *equal = '\0';
        Property* property_ptr = property_new(trim(key), trim(equal + 1));
        property_list_add_property(properties, property_ptr);

        // the list now owns the strings, so free only the temporary wrapper
        free(property_ptr);
    }

    fclose(properties_file);

    return properties;
}


void property_free_properties(Properties* properties)
{
    PropertyListElement* current = properties->first;

    while (current->next)
    {
        PropertyListElement* removed = current;
        current = current->next;
        free(removed->property.key);
        free(removed->property.value);
        free(removed);
    }

    // the sentinel has no property strings to free
    free(current);
    free(properties);
}
