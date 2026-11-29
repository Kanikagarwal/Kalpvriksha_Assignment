#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// HASH_SIZE is a fixed size macro for hashmap capacity. 
// Currentsize is the size for the filled LRU Cache
// Capacity is a global variable for the capacity entered by user

#define HASH_SIZE 100
int currentSize = 0;
int capacity = 0;

// This is the node for the Doubly LinkedList
typedef struct Node
{
    int key;
    char *data;
    struct Node *prev;
    struct Node *next;
} Node;

// This is the node for the hashmap
typedef struct MapNode
{
    int key;
    struct Node *value;
    struct MapNode *next;
} MapNode;

Node *head;
Node *tail;
MapNode *table[HASH_SIZE];

// Initializes the LRU cache with the given capacity
void createCache(int cap)
{
    capacity = cap;
    currentSize = 0;
    head = NULL;
    tail = NULL;
    for (int i = 0; i < HASH_SIZE; i++)
    {
        table[i] = NULL;
    }
}
// Creates and returns a new doubly linked list node
Node *createNode(int key, char *data)
{
    Node *newNode = malloc(sizeof(Node));
    if (newNode == NULL)
    {
        printf("Memory allocation failed!");
        return NULL;
    }
    newNode->data = malloc(strlen(data) + 1);
    if (newNode->data == NULL)
    {
        printf("Data allocation failed!\n");
        free(newNode);
        return NULL;
    }
    strcpy(newNode->data, data);
    newNode->key = key;
    newNode->prev = NULL;
    newNode->next = NULL;
    return newNode;
}
// Removes a node from the doubly linked list
void removeNode(Node *node)
{
    if (node == NULL)
        return;
    if (head == NULL)
    {
        printf("Nothing to remove");
        return;
    }
    if (node->prev != NULL)
    {
        node->prev->next = node->next;
    }
    else
    {
        head = node->next;
    }
    if (node->next != NULL)
    {
        node->next->prev = node->prev;
    }
    else
    {
        tail = node->prev;
    }
    node->next = NULL;
    node->prev = NULL;
}
// Inserts a new node at the front (MRU position)
Node *insertNodeAtFront(int key, char *data)
{
    Node *newNode = createNode(key, data);

    if (newNode == NULL)
        return NULL;

    if (head == NULL)
    {
        head = newNode;
        tail = newNode;
    }
    else
    {
        head->prev = newNode;
        newNode->next = head;
        head = newNode;
    }

    return newNode;
}
// Moves an existing node to the front (MRU position)
void moveNodeToFront(Node *node)
{
    if (head == node)
        return;
    removeNode(node);
    node->next = head;
    head->prev = node;
    head = node;
    node->prev = NULL;
}
// Calculates the hash table index for a given key
int hashFunction(int key)
{
    return key % HASH_SIZE;
}
// Searches for a key in the hash table
MapNode *findKey(int key)
{
    int index = hashFunction(key);
    MapNode *temp = table[index];
    while (temp != NULL)
    {
        if (temp->key == key)
        {
            return temp;
        }
        temp = temp->next;
    }
    return NULL;
}
// Creates and returns a new hash map node
MapNode *createMapNode(int key, Node *value)
{
    MapNode *newNode = malloc(sizeof(MapNode));
    if (newNode == NULL)
    {
        printf("Memory allocation failed!");
        return NULL;
    }

    newNode->key = key;
    newNode->value = value;
    newNode->next = NULL;
    return newNode;
}
// Inserts a key-node pair into the hash map
int insertMap(int key, Node *value)
{
    int index = hashFunction(key);

    MapNode *newNode = createMapNode(key, value);

    if (newNode == NULL)
        return 0;

    newNode->next = table[index];
    table[index] = newNode;

    return 1;
}
// Removes a key from the hash map
void removeMap(int key)
{
    int index = hashFunction(key);
    MapNode *temp = table[index];
    if (temp == NULL)
        return;
    if (temp->key == key)
    {
        table[index] = temp->next;
        free(temp);
        return;
    }
    while (temp->next != NULL)
    {
        if (temp->next->key == key)
        {
            MapNode *removedNode = temp->next;
            temp->next = temp->next->next;
            free(removedNode);
            return;
        }
        temp = temp->next;
    }
}
// Removes the least recently used node from the cache
void evictLRU()
{
    if (tail == NULL)
        return;
    int key = tail->key;
    Node *removedNode = tail;
    removeMap(key);
    removeNode(removedNode);
    free(removedNode->data);
    free(removedNode);
}
// Retrieves a value and marks its node as most recently used
char *get(int key)
{
    MapNode *node = findKey(key);
    if (node == NULL)
        return NULL;
    Node *removed = node->value;
    char *data = removed->data;
    moveNodeToFront(removed);
    return data;
}
// Inserts a new key-value pair or updates an existing key
void put(int key, char *value)
{
    if (capacity <= 0)
        return;
    MapNode *node = findKey(key);
    // If the key is already present
    if (node != NULL)
    {
        Node *updateNode = node->value;

        char *newData = malloc(strlen(value) + 1);

        if (newData == NULL)
        {
            printf("Memory allocation failed!\n");
            return;
        }

        strcpy(newData, value);

        free(updateNode->data);
        updateNode->data = newData;

        moveNodeToFront(updateNode);
        return;
    }
    if (currentSize == capacity)
    {
        evictLRU();
        currentSize--;
    }

    Node *newNode = insertNodeAtFront(key, value);

    if (newNode == NULL)
        return;

    if (insertMap(key, newNode) == 0)
    {
        removeNode(newNode);
        free(newNode->data);
        free(newNode);
        return;
    }

    currentSize++;
}

int main()
{
    int cap;
    int key;
    char value[100];
    int choice;

    printf("Enter cache capacity: ");
    scanf("%d", &cap);

    // Initializing the LRU Cache
    createCache(cap);

    while (1)
    {
        printf("\n--- LRU CACHE MENU ---\n");
        printf("1. Put (Insert/Update)\n");
        printf("2. Get (Retrieve)\n");
        printf("3. Exit\n");
        printf("Enter your choice: ");
        scanf("%d", &choice);

        switch (choice)
        {
        case 1:
            printf("Enter key: ");
            scanf("%d", &key);

            printf("Enter value: ");
            scanf("%99s", value);
            // Adding item into the cache
            put(key, value);
            printf("Value inserted/updated successfully!\n");
            break;

        case 2:
            printf("Enter key to search: ");
            scanf("%d", &key);

            // Retrieving the value from the cache
            char *result = get(key);

            if (result != NULL)
            {
                printf("Data found: %s\n", result);
            }
            else
            {
                printf("NULL\n");
            }
            break;

        case 3:
            printf("Exiting...\n");
            return 0;

        default:
            printf("Invalid choice! Try again.\n");
        }
    }

    return 0;
}