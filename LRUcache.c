#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_TABLE_SIZE 2003
#define MAX_STR_LEN 256

typedef struct Node{
    int key;
    char data[MAX_STR_LEN];
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct HashEntry{
    int key;
    Node *queueNode;
    struct HashEntry *next;
} HashEntry;

typedef struct LRUCache{
    int capacity;
    int size;
    Node *head;
    Node *tail;
    HashEntry *table[MAX_TABLE_SIZE];
} LRUCache;

// Function ProtoTypes
unsigned int hashFunction(int key);
Node *hashGet(LRUCache *cache, int key);
void hashPut(LRUCache *cache, int key, Node *queueNode);
void hashRemove(LRUCache *cache, int key);
Node *createQueueNode(int key, char *data);
void removeNode(Node *node);
void insertatFront(LRUCache *cache, Node *node);
void movetoFront(LRUCache *cache, Node *node);
LRUCache *createCache(int capacity);
char *get(LRUCache *cache, int key);
void put(LRUCache *cache, int key, char *value);
void freeCache(LRUCache *cache);

// Computes valid bucket index for integer key
unsigned int hashFunction(int key){
    unsigned int k = (key < 0) ? (unsigned int)(-(long long)key) : (unsigned int) key;
    return k % MAX_TABLE_SIZE;
}

// Retrieves queue node pointer associated with key from hash table
Node *hashGet(LRUCache *cache, int key){
    unsigned int idx = hashFunction(key);
    HashEntry* curr = cache->table[idx];

    while(curr != NULL){
        if(curr->key == key){
            return curr->queueNode;
        }
        curr = curr->next;
    }
    return NULL;
}

// Inserts a key-node mapping into hash table
void hashPut(LRUCache *cache, int key, Node *queueNode){
    unsigned int idx = hashFunction(key);
    HashEntry *curr = cache->table[idx];
    while(curr != NULL){
        if(curr->key == key){
            curr->queueNode = queueNode;
            return;
        }
        curr = curr->next;
    }
    HashEntry *newEntry = (HashEntry*)malloc(sizeof(HashEntry));
    newEntry->key = key;
    newEntry->queueNode = queueNode;
    newEntry->next = cache->table[idx];
    cache->table[idx] = newEntry;
}

// Deletes key's entry from hash table and free memory
void hashRemove(LRUCache *cache, int key){
    unsigned int idx = hashFunction(key);
    HashEntry *curr = cache->table[idx];
    HashEntry *prev = NULL;

    while(curr != NULL){
        if(curr->key == key){
            if(prev == NULL){
                cache->table[idx] = curr->next;
            } else{
                prev->next = curr->next;
            }
            free(curr);
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

// Allocates and initializes new doubly LL with key and data
Node *createQueueNode(int key, char *data){
    Node *newNode = (Node*)malloc(sizeof(Node));
    newNode->key = key;
    strncpy(newNode->data, data, MAX_STR_LEN - 1);
    newNode->data[MAX_STR_LEN - 1] = '\0';
    newNode->prev = NULL;
    newNode->next = NULL;
    return newNode;
}

// Unlinks a node from its current position
void removeNode(Node *node){
    node->prev->next = node->next;
    node->next->prev = node->prev;
}

// Inserts a node directly after dummy head
void insertatFront(LRUCache *cache, Node *node){
    node->next = cache->head->next;
    node->prev = cache->head;
    cache->head->next->prev = node;
    cache->head->next = node;
}

// Moves Node to front of List
void movetoFront(LRUCache *cache, Node *node){
    removeNode(node);
    insertatFront(cache, node);
}

// Initializes empty LRU Cache with specified capacity
LRUCache *createCache(int capacity){
    LRUCache *cache = (LRUCache*)malloc(sizeof(LRUCache));
    cache->capacity = capacity;
    cache->size = 0;

    for(int i=0 ; i<MAX_TABLE_SIZE ; i++){
        cache->table[i] = NULL;
    }

    cache->head = createQueueNode(-1, "");
    cache->tail = createQueueNode(-1, "");
    cache->head->next = cache->tail;
    cache->tail->prev = cache->head;
    return cache;
}

// Looks up key in cache, and mark it most recently used
char *get(LRUCache *cache, int key){
    Node *node = hashGet(cache, key);
    if(node == NULL) return "null";

    movetoFront(cache, node);
    return node->data;
}

// Inserts/Updates key-value pair in cache
void put(LRUCache *cache, int key, char *value){
    Node *existingNode = hashGet(cache, key);
    if(existingNode != NULL){
        strncpy(existingNode->data, value, MAX_STR_LEN - 1);
        existingNode->data[MAX_STR_LEN - 1] = '\0';
        movetoFront(cache, existingNode);
    } else{
        if(cache->size == cache->capacity){
            Node *lruNode = cache->tail->prev;
            hashRemove(cache, lruNode->key);
            removeNode(lruNode);
            free(lruNode);
            cache->size--;
        }
        Node *newNode = createQueueNode(key, value);
        insertatFront(cache, newNode);
        hashPut(cache, key, newNode);
        cache->size++;
    }
}

// Free all LL nodes, hash table entries, and cache structure itself
void freeCache(LRUCache *cache){
    if(cache == NULL) return;

    Node *currNode = cache->head;
    while(currNode != NULL){
        Node *nextNode = currNode->next;
        free(currNode);
        currNode = nextNode;
    }

    for(int i=0 ; i<MAX_TABLE_SIZE; i++){
        HashEntry *currEntry = cache->table[i];
        while(currEntry != NULL){
            HashEntry *nextEntry = currEntry->next;
            free(currEntry);
            currEntry = nextEntry;
        }
    }
    free(cache);
}

int main(){
    LRUCache *cache = NULL;
    char command[32];

    while(scanf("%31s", command) == 1){
        if(strcmp(command, "exit") == 0) break;
        else if(strcmp(command, "createCache") == 0){
            int size;
            if(scanf("%d", &size) == 1){
                freeCache(cache);
                cache = createCache(size);
            }
        } else if(strcmp(command, "put") == 0){
            int key;
            char data[MAX_STR_LEN];
            if(scanf("%d %255s", &key, data) == 2 && cache != NULL){
                put(cache, key, data);
            }
        } else if(strcmp(command, "get") == 0){
            int key;
            if(scanf("%d", &key) == 1 && cache != NULL){
                printf("%s\n", get(cache, key));
            }
        }
    }
    freeCache(cache);
    return 0;
}