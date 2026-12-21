#include <stdio.h>
#include <ctype.h>
#include <pthread.h>
#include <stdlib.h>
#include <limits.h>

#define MAX_ITEMS 100000
#define MAX_WORKERS 10
#define MAX_BUFF_CAP 1000

typedef struct BoundedBuffer {
    int *items;
    int capacity;
    int front;
    int rear;
    int count;
    int closed;
    pthread_mutex_t lock;
    pthread_cond_t notFull;
    pthread_cond_t notEmpty;
} BoundedBuffer;

typedef struct ProducerTask {
    BoundedBuffer *buff;
    int *source;
    int start_idx;
    int num_items;
} ProducerTask;

typedef struct ConsumerTask {
    BoundedBuffer *buff;
    int consumed_count;
    long long sum;
} ConsumerTask;

int readInt(int max_val, int *result){
    int ch = getchar();
    while(ch != EOF && isspace((unsigned char) ch)){
        ch = getchar();
    }

    if(ch == EOF || !isdigit((unsigned char) ch)){
        return 0;
    }

    int value = 0;
    while(ch != EOF && isdigit((unsigned char) ch)){
        int digit = ch - '0';
        if(value > (max_val - digit) / 10){
            return 0;
        }
        value = value * 10 + digit;
        ch = getchar();
    }

    if(ch != EOF && !isspace((unsigned char) ch)){
        return 0;
    }

    if(value <= 0 ) return 0;
    
    *result = value;
    return 1;
}

int initializeBuffer(BoundedBuffer *buff, int capacity){
    buff->items = malloc((size_t)capacity * sizeof(int));
    if(buff->items == NULL){
        return 0;
    }
    buff->capacity = capacity;
    buff->front = 0;
    buff->rear = 0;
    buff->count = 0;
    buff->closed = 0;

    if(pthread_mutex_init(&buff->lock, NULL) != 0){
        free(buff->items);
        buff->items = NULL;
        return 0;
    }

    if(pthread_cond_init(&buff->notFull, NULL) != 0){
        pthread_mutex_destroy(&buff->lock);
        free(buff->items);
        buff->items = NULL;
        return 0;
    }

    if(pthread_cond_init(&buff->notEmpty, NULL) != 0){
        pthread_cond_destroy(&buff->notFull);
        pthread_mutex_destroy(&buff->lock);
        free(buff->items);
        buff->items = NULL;
        return 0;
    }
    return 1;
}

static void insert(BoundedBuffer *buff, int value){
    pthread_mutex_lock(&buff->lock);

    while(buff->count == buff->capacity){
        pthread_cond_wait(&buff->notFull, &buff->lock);
    }

    buff->items[buff->rear] = value;
    buff->rear = (buff->rear + 1) % buff->capacity;
    buff->count++;

    pthread_cond_signal(&buff->notEmpty);
    pthread_mutex_unlock(&buff->lock);
}

static int removeItem(BoundedBuffer *buff, int *outValue){
    pthread_mutex_lock(&buff->lock);

    while(buff->count == 0 && !buff->closed){
        pthread_cond_wait(&buff->notEmpty, &buff->lock);
    }

    if(buff->count == 0 && buff->closed){
        pthread_mutex_unlock(&buff->lock);
        return 0;
    }

    *outValue = buff->items[buff->front];
    buff->front = (buff->front + 1) % buff->capacity;
    buff->count--;

    pthread_cond_signal(&buff->notFull);
    pthread_mutex_unlock(&buff->lock);
    return 1;
}

static void shutdownBuffer(BoundedBuffer *buff){
    pthread_mutex_lock(&buff->lock);
    buff->closed = 1;
    pthread_cond_broadcast(&buff->notEmpty);
    pthread_mutex_unlock(&buff->lock);
}

static void destroyBuffer(BoundedBuffer *buff){
    pthread_cond_destroy(&buff->notEmpty);
    pthread_cond_destroy(&buff->notFull);
    pthread_mutex_destroy(&buff->lock);
    free(buff->items);
    buff->items = NULL;
}

static void *produce(void *arg){
    ProducerTask *task = (ProducerTask *)arg;
    int endIdx = task->start_idx + task->num_items;

    for(int i=task->start_idx; i<endIdx ; i++){
        insert(task->buff, task->source[i]);
    }
    return NULL;
}

static void *consume(void *arg){
    ConsumerTask *task = (ConsumerTask *)arg;
    int item = 0;

    while(removeItem(task->buff, &item)){
        task->consumed_count++;
        task->sum += item;
    }
    return NULL;
}

int main(){
    int numElements = 0;
    int numProducers = 0;
    int numConsumers = 0;
    int buffCapacity = 0;

    if(!readInt(MAX_ITEMS, &numElements) || !readInt(MAX_WORKERS, &numProducers) || !readInt(MAX_WORKERS, &numConsumers) || !readInt(MAX_BUFF_CAP, &buffCapacity)){
        printf("Error: Invalid header parameters.\n");
        return EXIT_FAILURE;
    }

    int *inputData = malloc((size_t) numElements * sizeof(int));
    if(inputData == NULL){
        printf("Error: Memory allocation failed for input data.\n");
        return EXIT_FAILURE;
    }

    for(int i=0 ; i<numElements; i++){
        if(!readInt(INT_MAX, &inputData[i])){
            printf("Error: Invalid element at index %d\n", i);
            free(inputData);
            return EXIT_FAILURE;
        }
    }

    BoundedBuffer buffer;
    if(!initializeBuffer(&buffer, buffCapacity)){
        printf("Error: Failed to initialize bouned buffer.\n");
        free(inputData);
        return EXIT_FAILURE;
    }

    pthread_t producers[MAX_WORKERS];
    pthread_t consumers[MAX_WORKERS];
    ProducerTask prod_tasks[MAX_WORKERS];
    ConsumerTask cons_tasks[MAX_WORKERS];

    int startedProducers = 0;
    int startedConsumers = 0;

    for(int i=0 ; i<numConsumers; i++){
        cons_tasks[i].buff = &buffer;
        cons_tasks[i].consumed_count = 0;
        cons_tasks[i].sum = 0;

        if(pthread_create(&consumers[i], NULL, consume, &cons_tasks[i]) != 0) break;
        startedConsumers++;
    }

    if(startedConsumers == numConsumers){
        int baseShare = numElements / numProducers;
        int extra = numElements % numProducers;
        int offset = 0;

        for(int i=0 ; i<numProducers; i++){
            int share = baseShare + (i < extra ? 1 : 0);
            prod_tasks[i].buff = &buffer;
            prod_tasks[i].source = inputData;
            prod_tasks[i].start_idx = offset;
            prod_tasks[i].num_items = share;
            offset += share;

            if(pthread_create(&producers[i], NULL, produce, &prod_tasks[i]) != 0) break;
            startedProducers++;
        }
    }
    for(int i=0 ; i<startedProducers; i++){
        pthread_join(producers[i], NULL);
    }

    shutdownBuffer(&buffer);
    for(int i=0 ; i<startedConsumers; i++){
        pthread_join(consumers[i], NULL);
    }

    destroyBuffer(&buffer);
    free(inputData);

    if(startedConsumers != numConsumers || startedProducers != numProducers){
        printf("Error: Failed to create all required threads.\n");
        return EXIT_FAILURE;
    }

    int totalConsumed = 0;
    long long totalSum = 0;

    for(int i=0 ; i<numConsumers; i++){
        totalConsumed += cons_tasks[i].consumed_count;
        totalSum += cons_tasks[i].sum;
    }

    printf("Total elements consumed: %d\n", totalConsumed);
    printf("Sum of elements: %lld\n", totalSum);

    return 0;
}