
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HASH_SIZE 101
#define NAME_SIZE 64

void waitOneSecond() {
    clock_t start = clock();
    while ((double)(clock() - start) / CLOCKS_PER_SEC < 1.0) {
    }
}

typedef enum {
    READY,
    WAITING,
    RUNNING,
    TERMINATED
} ProcessState;

typedef struct Process {
    int pid;
    char name[NAME_SIZE];
    int burst_time;
    int io_start;
    int io_duration;
    int cpu_used;
    int io_left;
    int io_done;
    int finish_time;
    int killed;
    ProcessState state;
    struct Process *hash_next;
} Process;

typedef struct Node {
    Process *process;
    struct Node *next;
} Node;

typedef struct {
    Node *front;
    Node *rear;
} Queue;

typedef struct {
    Process *buckets[HASH_SIZE];
} HashMap;

typedef struct {
    int pid;
    int kill_time;
} KillEvent;

typedef struct {
    KillEvent *events;
    int count;
    int capacity;
} KillList;


/* Queue functions */

void initQueue(Queue *q) {
    q->front = NULL;
    q->rear = NULL;
}

int isEmpty(Queue *q) {
    return q->front == NULL;
}

void enqueue(Queue *q, Process *p) {
    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL) {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    newNode->process = p;
    newNode->next = NULL;

    if (q->rear == NULL) {
        q->front = newNode;
        q->rear = newNode;
    } else {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}

Process *dequeue(Queue *q) {
    if (isEmpty(q)) {
        return NULL;
    }

    Node *temp = q->front;
    Process *p = temp->process;

    q->front = q->front->next;

    if (q->front == NULL) {
        q->rear = NULL;
    }

    free(temp);
    return p;
}

void removeProcess(Queue *q, int pid) {
    Node *curr = q->front;
    Node *prev = NULL;

    while (curr != NULL) {
        if (curr->process->pid == pid) {
            if (prev == NULL) {
                q->front = curr->next;
            } else {
                prev->next = curr->next;
            }

            if (q->rear == curr) {
                q->rear = prev;
            }

            free(curr);
            return;
        }

        prev = curr;
        curr = curr->next;
    }
}


/* HashMap functions */

int hashFunction(int pid) {
    return ((pid % HASH_SIZE) + HASH_SIZE) % HASH_SIZE;
}

void initHashMap(HashMap *map) {
    for (int i = 0; i < HASH_SIZE; i++) {
        map->buckets[i] = NULL;
    }
}

void insertProcess(HashMap *map, Process *p) {
    int index = hashFunction(p->pid);
    p->hash_next = map->buckets[index];
    map->buckets[index] = p;
}

Process *findProcess(HashMap *map, int pid) {
    int index = hashFunction(pid);
    Process *curr = map->buckets[index];

    while (curr != NULL) {
        if (curr->pid == pid) {
            return curr;
        }

        curr = curr->hash_next;
    }

    return NULL;
}


/* Kill event functions */

void initKillList(KillList *list) {
    list->events = NULL;
    list->count = 0;
    list->capacity = 0;
}

void addKillEvent(KillList *list, int pid, int time) {
    if (list->count == list->capacity) {
        int newCapacity = list->capacity == 0 ? 4 : list->capacity * 2;

        KillEvent *temp = realloc(list->events, newCapacity * sizeof(KillEvent));

        if (temp == NULL) {
            printf("Memory allocation failed.\n");
            exit(1);
        }

        list->events = temp;
        list->capacity = newCapacity;
    }

    list->events[list->count].pid = pid;
    list->events[list->count].kill_time = time;
    list->count++;
}

int compareKills(const void *a, const void *b) {
    const KillEvent *first = a;
    const KillEvent *second = b;

    if (first->kill_time < second->kill_time) return -1;
    if (first->kill_time > second->kill_time) return 1;

    return 0;
}


/* Process functions */

Process *createProcess(char name[], int pid, int burst, int ioStart, int ioDuration) {
    Process *p = malloc(sizeof(Process));

    if (p == NULL) {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    p->pid = pid;
    strcpy(p->name, name);

    p->burst_time = burst;
    p->io_start = ioStart;
    p->io_duration = ioDuration;

    p->cpu_used = 0;
    p->io_left = 0;
    p->io_done = 0;

    p->finish_time = 0;
    p->killed = 0;

    p->state = READY;
    p->hash_next = NULL;

    return p;
}

void finishProcess(Process *p, Queue *terminated, int time, int killed) {
    p->state = TERMINATED;
    p->finish_time = time;
    p->killed = killed;

    enqueue(terminated, p);
}


/* Handle KILL events */

void handleKills(KillList *kills, int *nextKill, int time, HashMap *map, Queue *ready, Queue *waiting, Queue *terminated, Process **running) {
    while (*nextKill < kills->count && kills->events[*nextKill].kill_time <= time) {
        int pid = kills->events[*nextKill].pid;
        Process *p = findProcess(map, pid);

        if (p != NULL && p->state != TERMINATED) {
            removeProcess(ready, pid);
            removeProcess(waiting, pid);

            if (*running != NULL && (*running)->pid == pid) {
                *running = NULL;
            }

            finishProcess(p, terminated, time, 1);
        }

        (*nextKill)++;
    }
}


/* Update all waiting processes */

void updateIO(Queue *waiting, Queue *ready) {
    Node *curr = waiting->front;
    Node *prev = NULL;

    while (curr != NULL) {
        Process *p = curr->process;
        p->io_left--;

        if (p->io_left <= 0) {
            Node *temp = curr;

            if (prev == NULL) {
                waiting->front = curr->next;
            } else {
                prev->next = curr->next;
            }

            if (waiting->rear == curr) {
                waiting->rear = prev;
            }

            curr = curr->next;
            free(temp);

            p->state = READY;
            enqueue(ready, p);
        } else {
            prev = curr;
            curr = curr->next;
        }
    }
}


/* FCFS Scheduler */

void runScheduler(HashMap *map, Queue *ready, Queue *waiting, Queue *terminated, KillList *kills, int processCount) {
    int time = 0;
    int completed = 0;
    int nextKill = 0;

    Process *running = NULL;

    if (kills->count > 0) {
        qsort(kills->events, kills->count, sizeof(KillEvent), compareKills);
    }

    while (completed < processCount) {

        /* Apply kill events at the start of the tick */

        handleKills(kills, &nextKill, time, map, ready, waiting, terminated, &running);

        /* Select the next process */

        if (running == NULL && !isEmpty(ready)) {
            running = dequeue(ready);
            running->state = RUNNING;
        }

        /* CPU is idle */

        if (running == NULL) {
            if (isEmpty(waiting)) {
                break;
            }

            waitOneSecond();
            time++;

            updateIO(waiting, ready);
        }

        /* Execute one CPU time unit */

        else {
            waitOneSecond();

            running->cpu_used++;

            /* Existing I/O operations progress in parallel */

            updateIO(waiting, ready);

            time++;

            /* Check whether the process needs I/O */

            if (!running->io_done && running->io_start >= 0 && running->cpu_used == running->io_start && running->io_duration > 0) {
                running->io_done = 1;
                running->io_left = running->io_duration;
                running->state = WAITING;

                enqueue(waiting, running);
                running = NULL;
            }

            /* Check whether process has completed */

            else if (running != NULL && running->cpu_used >= running->burst_time) {
                finishProcess(running, terminated, time, 0);
                running = NULL;
            }
        }

        /* Count terminated processes */

        completed = 0;
        Node *temp = terminated->front;

        while (temp != NULL) {
            completed++;
            temp = temp->next;
        }
    }
}


/* Display results */

void printResults(Process **processes, int count) {
    printf("\n");
    printf("------------------------------------------------------------\n");
    printf("PID Name CPU IO Status Turnaround Waiting\n");
    printf("------------------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        Process *p = processes[i];
        int ioTime = p->io_duration;

        if (p->killed) {
            char status[30];
            snprintf(status, sizeof(status), "KILLED at %d", p->finish_time);
            printf("%d %s %d %d %s - -\n", p->pid, p->name, p->burst_time, ioTime, status);
        } else {
            int turnaround = p->finish_time;
            int waitingTime = turnaround - p->cpu_used;
            printf("%d %s %d %d OK %d %d\n", p->pid, p->name, p->burst_time, ioTime, turnaround, waitingTime);
        }
    }

    printf("------------------------------------------------------------\n");
}


/* Free allocated memory */

void freeQueues(Queue *q) {
    while (!isEmpty(q)) {
        dequeue(q);
    }
}

void freeMemory(Process **processes, int count, Queue *ready, Queue *waiting, Queue *terminated, KillList *kills) {
    freeQueues(ready);
    freeQueues(waiting);
    freeQueues(terminated);

    for (int i = 0; i < count; i++) {
        free(processes[i]);
    }

    free(processes);
    free(kills->events);
}


/* Main function */

int main() {
    HashMap map;

    Queue ready;
    Queue waiting;
    Queue terminated;

    KillList kills;

    initHashMap(&map);

    initQueue(&ready);
    initQueue(&waiting);
    initQueue(&terminated);

    initKillList(&kills);

    Process **processes = NULL;

    int processCount = 0;
    int capacity = 0;

    char input[NAME_SIZE];

    printf("Enter process details:\n");
    printf("Format: name PID burst_time io_start io_duration\n");
    printf("For no I/O, enter - -\n");
    printf("For kill event, enter KILL PID time\n");
    printf("Enter END when finished.\n\n");

    while (scanf("%63s", input) == 1) {
        if (strcmp(input, "END") == 0) {
            break;
        }

        /* Read KILL event */

        if (strcmp(input, "KILL") == 0 || strcmp(input, "kill") == 0) {
            int pid, killTime;

            if (scanf("%d %d", &pid, &killTime) != 2 || killTime < 0) {
                printf("Invalid KILL event.\n");
                break;
            }

            addKillEvent(&kills, pid, killTime);
        }

        /* Read process details */

        else {
            int pid, burst;
            char ioStartText[NAME_SIZE];
            char ioDurationText[NAME_SIZE];

            if (scanf("%d %d %63s %63s", &pid, &burst, ioStartText, ioDurationText) != 4) {
                printf("Invalid process details.\n");
                break;
            }

            int ioStart = -1;
            int ioDuration = 0;

            int noIO = strcmp(ioStartText, "-") == 0 && strcmp(ioDurationText, "-") == 0;

            if (!noIO) {
                if (strcmp(ioStartText, "-") == 0 || strcmp(ioDurationText, "-") == 0) {
                    printf("Invalid I/O values.\n");
                    continue;
                }

                char *end1;
                char *end2;

                long startValue = strtol(ioStartText, &end1, 10);
                long durationValue = strtol(ioDurationText, &end2, 10);

                if (*end1 != '\0' || *end2 != '\0' || startValue > 2147483647L || durationValue > 2147483647L || startValue < 0 || durationValue < 0) {
                    printf("Invalid I/O values.\n");
                    continue;
                }

                ioStart = (int)startValue;
                ioDuration = (int)durationValue;
            }

            if (pid < 0 || burst <= 0 || (ioDuration > 0 && (ioStart <= 0 || ioStart >= burst))) {
                printf("Invalid process values.\n");
                continue;
            }

            if (findProcess(&map, pid) != NULL) {
                printf("Duplicate PID. Process ignored.\n");
                continue;
            }

            Process *p = createProcess(input, pid, burst, ioStart, ioDuration);

            insertProcess(&map, p);
            enqueue(&ready, p);

            /* Dynamic process array */

            if (processCount == capacity) {
                int newCapacity = capacity == 0 ? 5 : capacity * 2;

                Process **temp = realloc(processes, newCapacity * sizeof(Process *));

                if (temp == NULL) {
                    printf("Memory allocation failed.\n");
                    exit(1);
                }

                processes = temp;
                capacity = newCapacity;
            }

            processes[processCount] = p;
            processCount++;
        }
    }

    if (processCount == 0) {
        printf("No processes entered.\n");
        free(processes);
        free(kills.events);
        return 0;
    }

    /* Run FCFS scheduler */

    runScheduler(&map, &ready, &waiting, &terminated, &kills, processCount);

    /* Display final results */

    printResults(processes, processCount);

    /* Free memory */

    freeMemory(processes, processCount, &ready, &waiting, &terminated, &kills);

    return 0;
}
