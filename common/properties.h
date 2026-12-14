#ifndef PROPERTIES_H
#define PROPERTIES_H

typedef struct
{
    char* key;
    char* value;
} Property;

typedef struct property_list_element_struct
{
    Property property;
    struct property_list_element_struct* next;
} PropertyListElement;

typedef struct
{
    PropertyListElement* first;
    PropertyListElement* last;
} Properties;

Properties* property_list_new(void);

Property* property_new(const char* key, const char* value);

void property_list_add_property(Properties* properties, Property* property);

Properties* property_read_properties(const char* properties_file_string);

const char* property_get_property(const Properties* properties, const char* key);

void property_free_properties(Properties* properties);

#endif