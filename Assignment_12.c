
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

typedef struct
{
    int *arr;
    int capacity;
    int front;
    int rear;
    int count;
    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
} Buffer;

typedef struct
{
    int start;
    int end;
    int *values;
} ProducerArgs;

Buffer buffer;

int totalItems;
int consumedCount = 0;
long long totalSum = 0;

// Initialize buffer
void initializeBuffer(int capacity)
{

    buffer.arr = malloc(capacity * sizeof(int));

    if (buffer.arr == NULL)
    {
        printf("Memory allocation failed\n");
        exit(1);
    }

    buffer.capacity = capacity;
    buffer.front = 0;
    buffer.rear = 0;
    buffer.count = 0;

    pthread_mutex_init(&buffer.mutex, NULL);
    pthread_cond_init(&buffer.not_full, NULL);
    pthread_cond_init(&buffer.not_empty, NULL);
}

// Insert an element into buffer
void insert(int value)
{

    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == buffer.capacity)
    {
        pthread_cond_wait(&buffer.not_full, &buffer.mutex);
    }

    buffer.arr[buffer.rear] = value;

    buffer.rear = (buffer.rear + 1) % buffer.capacity;
    buffer.count++;

    pthread_cond_signal(&buffer.not_empty);

    pthread_mutex_unlock(&buffer.mutex);
}

// Remove an element from buffer
// Returns 1 if an element is removed, otherwise 0
int removeItem(int *value)
{

    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == 0 && consumedCount < totalItems)
    {
        pthread_cond_wait(&buffer.not_empty, &buffer.mutex);
    }

    // All elements have been consumed
    if (buffer.count == 0 && consumedCount == totalItems)
    {

        pthread_mutex_unlock(&buffer.mutex);
        return 0;
    }

    *value = buffer.arr[buffer.front];

    buffer.front = (buffer.front + 1) % buffer.capacity;
    buffer.count--;

    consumedCount++;
    totalSum += *value;

    pthread_cond_signal(&buffer.not_full);

    // Wake up other consumers when all elements are consumed
    if (consumedCount == totalItems)
    {
        pthread_cond_broadcast(&buffer.not_empty);
    }

    pthread_mutex_unlock(&buffer.mutex);

    return 1;
}

// Producer thread
void *produce(void *arg)
{

    ProducerArgs *data = (ProducerArgs *)arg;

    for (int i = data->start; i < data->end; i++)
    {

        insert(data->values[i]);
    }

    return NULL;
}

// Consumer thread
void *consume(void *arg)
{

    int value;

    while (removeItem(&value))
    {
        // Element has been consumed
    }

    return NULL;
}

// Destroy buffer
void destroyBuffer()
{

    pthread_mutex_destroy(&buffer.mutex);

    pthread_cond_destroy(&buffer.not_full);
    pthread_cond_destroy(&buffer.not_empty);

    free(buffer.arr);
}

int main()
{

    int N, P, C, S;

    scanf("%d %d %d %d", &N, &P, &C, &S);

    if (N < 1 || N > 100000 ||
        P < 1 || P > 10 ||
        C < 1 || C > 10 ||
        S < 1 || S > 1000)
    {

        printf("Invalid input\n");
        return 1;
    }

    int *values = malloc(N * sizeof(int));

    if (values == NULL)
    {
        printf("Memory allocation failed\n");
        return 1;
    }

    for (int i = 0; i < N; i++)
    {

        scanf("%d", &values[i]);

        if (values[i] <= 0)
        {
            printf("Invalid input\n");
            free(values);
            return 1;
        }
    }

    totalItems = N;

    initializeBuffer(S);

    pthread_t producers[P];
    pthread_t consumers[C];

    ProducerArgs args[P];

    // Create consumer threads
    for (int i = 0; i < C; i++)
    {

        if (pthread_create(&consumers[i], NULL, consume, NULL) != 0)
        {
            perror("Consumer thread creation failed");
            exit(1);
        }
    }

    // Divide input elements among producers
    for (int i = 0; i < P; i++)
    {

        args[i].start = (i * N) / P;
        args[i].end = ((i + 1) * N) / P;
        args[i].values = values;

        if (pthread_create(&producers[i], NULL, produce, &args[i]) != 0)
        {
            perror("Producer thread creation failed");
            exit(1);
        }
    }

    // Wait for all producers
    for (int i = 0; i < P; i++)
    {

        pthread_join(producers[i], NULL);
    }

    // Wait for all consumers
    for (int i = 0; i < C; i++)
    {
        pthread_join(consumers[i], NULL);
    }

    printf("Total elements consumed: %d\n", consumedCount);
    printf("Sum of elements: %lld\n", totalSum);

    free(values);

    destroyBuffer();

    return 0;
}
