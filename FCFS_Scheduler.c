#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define MAX_NAME 50
#define MAX_LINE 200
#define MAX_PROCS 100
#define MAX_EVENTS 100
#define HASH_SIZE 31

// Lifecycle states of a process
typedef enum State{
    STATE_READY = 0,
    STATE_RUNNING = 1,
    STATE_WAITING = 2,
    STATE_TERMINATED = 3
} State;

// Process Control Block for execution details storing
typedef struct PCB {
    char name[MAX_NAME];
    int pid;
    int burst;
    int io_start;
    int io_duration;

    int io_remaining;
    int io_done;
    int cpu_executed;

    int completion_time;
    int killed;
    State state;

    struct PCB *next;
    struct PCB *hash_next;
} PCB;

// FIFO LL queue for managing processes in ready, waiting and terminated states
typedef struct Queue{
    PCB *head, *tail;
    int count;
} Queue;

// Stores scheduled process termination event at clock tick
typedef struct KillEvent{
    int pid;
    int time;
    int processed;
} KillEvent;

// Encapsulates entire scheduler state 
typedef struct Scheduler{
    PCB *hash_map[HASH_SIZE];
    Queue ready;
    Queue waiting, terminated;
    PCB *running;
    int clock, total_processed, terminated_count;
} Scheduler;

// ProtoTypes
int hashFunction(int pid);
void insertHashMap(Scheduler *s, PCB *p);
PCB *findProcess(Scheduler *s, int pid);
void removeHashMap(Scheduler *s, int pid);
void initQueue(Queue *q);
void enqueue(Queue *q, PCB *p);
PCB *dequeue(Queue *q);
int removeFromQueue(Queue *q, PCB *target);
int readLine(char *buff, int size);
int readInt(const char *prompt, int min, int max);
int isValidName(const char *name);
void initScheduler(Scheduler *s);
PCB *createPCB(const char *name, int pid, int burst, int io_start, int io_duration);
void loadProcess(Scheduler *s, int count, int order_pids[]);
void loadKillEvents(Scheduler *s, KillEvent events[], int count);
void terminateProcess(Scheduler *s, PCB *p, int time, int killed);
void applyKillEvents(Scheduler *s, KillEvent events[],int kill_count);
void updateWaitingQueue(Scheduler *s);
void runScheduler(Scheduler *s, KillEvent events[], int kill_Count);
void displayResults(Scheduler *s, int order_pids[]);

// Computes non-negative hashmap bucket
int hashFunction(int pid){
    return (pid % HASH_SIZE + HASH_SIZE) % HASH_SIZE;
}

// Inserts PCB into scheduler's Hashmap using seperate chaining
void insertHashMap(Scheduler *s, PCB *p){
    int idx = hashFunction(p->pid);
    p->hash_next = s->hash_map[idx];
    s->hash_map[idx] = p;
}

// Looks up and returns PCB Pointer by PID from Hashmap
PCB *findProcess(Scheduler *s, int pid){
    int idx = hashFunction(pid);
    PCB *curr = s->hash_map[idx];

    while(curr != NULL){
        if(curr->pid == pid) return curr;
        curr = curr->hash_next;
    }
    return NULL;
}

// Unlinks a PCB entry by PID from HashMap collision chain
void removeHashMap(Scheduler *s, int pid){
    int idx = hashFunction(pid);
    PCB *curr = s->hash_map[idx];
    PCB *prev = NULL;

    while(curr != NULL){
        if(curr->pid == pid){
            if(prev == NULL) s->hash_map[idx] = curr->hash_next;
            else prev->hash_next = curr->hash_next;
            return;
        }
        prev = curr;
        curr = curr->hash_next;
    }
}

// Initializes empty FIFO process queue
void initQueue(Queue *q){
    q->head = NULL;
    q->tail = NULL;
    q->count = 0;
}

// Appends a PCB to tail of specified queue
void enqueue(Queue *q, PCB *p){
    p->next = NULL;
    if(q->tail == NULL){
        q->head = q->tail = p;
    } else{
        q->tail->next = p;
        q->tail = p;
    }
    q->count++;
}

// Removes and returns PCB at head of specified queue
PCB *dequeue(Queue *q){
    PCB *p = q->head;
    if(p == NULL) return NULL;
    q->head = p->next;
    if(q->head == NULL) q->tail = NULL;
    p->next = NULL;
    q->count--;
    return p;
}

// Removes a specified target PCB node from anywhere inside a queue
int removeFromQueue(Queue *q, PCB *target){
    PCB *curr = q->head;
    PCB *prev = NULL;

    while(curr != NULL){
        if(curr == target){
            if(prev == NULL) q->head = curr->next;
            else prev->next = curr->next;
            if(q->tail == curr) q->tail = prev;
            curr->next = NULL;
            q->count--;
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

// Safely reads one line from input and flushes overflow characters
int readLine(char *buff, int size){
    if(fgets(buff, size, stdin) == NULL) return 0;
    if(strchr(buff, '\n') == NULL && !feof(stdin)){
        int ch;
        while((ch = getchar()) != '\n' && ch != EOF);
        return 0;
    }
    return 1;
}

// Reads Integer Safely between min and max
int readInt(const char *prompt, int min, int max){
    char line[MAX_LINE];
    int val;
    char extra;

    while(1){
        printf("%s", prompt);
        if(!readLine(line, MAX_LINE)){
            printf("Input ended unexpectedly. \n");
            exit(1);
        }
        if(sscanf(line, " %d %c", &val, &extra) == 1 && val >= min && val <= max){
            return val;
        }
        printf("Invalid input. Enter an integer between %d and %d. \n", min, max);
    }
}

//  Validates process name 
int isValidName(const char *name){
    if(name[0] == '\0') return 0;
    int valid = 0;

    for(int i=0 ; name[i] != '\0' ; i++){
        char ch = name[i];
        if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')){
            valid = 1;
        } else if(ch != ' '){
            return 0;
        }
    }
    return valid;
}

// Initializes all HashMap Buckets, queues and counters of a scheduler
void initScheduler(Scheduler *s){
    for(int i=0 ; i<HASH_SIZE; i++){
        s->hash_map[i] = NULL;
    }
    initQueue(&s->ready);
    initQueue(&s->waiting);
    initQueue(&s->terminated);
    s->running = NULL;
    s->clock = 0;
    s->total_processed = 0;
    s->terminated_count = 0;
}

// Allocates and initializes new process control block on heap
PCB *createPCB(const char *name, int pid, int burst, int io_start, int io_duration){
    PCB *p = (PCB *)malloc(sizeof(PCB));
    if(p == NULL){
        printf("Memory Allocation failed. \n");
        exit(1);
    }
    strcpy(p->name, name);
    p->pid = pid;
    p->burst = burst;
    p->io_start = io_start;
    p->io_duration = io_duration;

    p->io_remaining = 0;
    p->io_done = (io_duration == 0);
    p->cpu_executed = 0;
    p->completion_time = 0;
    p->killed = 0;
    p->state = STATE_READY;
    p->next = NULL;
    p->hash_next = NULL;
    return p;
}

// Reads, validates and enqueues all initial processes into ready queue & HashMap
void loadProcess(Scheduler *s, int count, int order_pids[]){
    char line[MAX_LINE];
    char name[MAX_NAME];
    char extra;
    int pid, burst, io_start, io_durr;
    int loaded = 0;

    printf("Enter process details (name, pid, burst, io_start, io_duration): \n");
    while(loaded < count){
        if(!readLine(line, MAX_LINE)){
            printf("Input ended early. \n");
            exit(1);
        }
        if(sscanf(line, " %49s %d %d %d %d %c", name, &pid, &burst, &io_start, &io_durr, &extra) != 5){
            printf("Invalid format. Re-enter the line: \n");
            continue;
        }

        if(!isValidName(name) || pid <= 0 || burst <= 0 || io_start < 0 || io_durr < 0){
            printf("Invalid values. Re-enter the line: \n");
            continue;
        }

        if(io_durr > 0 && io_start >= burst){
            printf("I/O start time must be less than CPU burst. Re-enter the line: \n");
            continue;
        }
        if(findProcess(s, pid) != NULL){
            printf("Duplicated PID %d. Re-enter line: \n", pid);
            continue;
        }
        PCB *p = createPCB(name, pid, burst, io_start, io_durr);
        insertHashMap(s, p);
        enqueue(&s->ready, p);
        order_pids[loaded] = pid;
        loaded++;
    }
    s->total_processed = count;
}

// Reads and validates scheduled KILL events for existing PIDs
void loadKillEvents(Scheduler *s, KillEvent events[], int count){
    char line[MAX_LINE];
    char cmd[MAX_NAME];
    char extra;
    int pid, time, loaded = 0;

    if(count > 0){
        printf("Enter kill events (Kill pid time): \n");
    }
    while(loaded < count){
        if(!readLine(line, MAX_LINE)){
            printf("Input ended early. \n");
            exit(1);
        }

        if(sscanf(line, " %49s %d %d %c", cmd, &pid, &time, &extra) != 3 || strcmp(cmd, "KILL") != 0 || time < 0){
            printf("Invalid KILL format. Re-enter the line: \n");
            continue;
        }
        if(findProcess(s, pid) == NULL){
            printf("PID %d not found. Re-enter the line: \n", pid);
            continue;
        }
        events[loaded].pid = pid;
        events[loaded].time = time;
        events[loaded].processed = 0;
        loaded++;
    }
}

// Marks process as terminated, records its completion time and move to terminated queue
void terminateProcess(Scheduler *s, PCB *p, int time, int killed){
    p->state = STATE_TERMINATED;
    p->completion_time = time;
    p->killed = killed;
    enqueue(&s->terminated, p);
    s->terminated_count++;
}

// Checks and executes any KILL events scheduled foe start of current clock
void applyKillEvents(Scheduler *s, KillEvent events[],int kill_count){
    for(int i=0 ; i<kill_count ; i++){
        if(events[i].processed || events[i].time != s->clock) continue;
        events[i].processed = 1;

        PCB *p = findProcess(s, events[i].pid);
        if(p == NULL || p->state == STATE_TERMINATED) continue;

        if(s->running == p){
            s->running = NULL;
        } else if(p->state == STATE_READY){
            removeFromQueue(&s->ready, p);
        } else if(p->state == STATE_WAITING){
            removeFromQueue(&s->waiting, p);
        }

        terminateProcess(s, p, s->clock, 1);
        printf("[Time %d] PID %d (%s) KILLED\n", s->clock, p->pid, p->name);
    }
}

// Documents remaining I/O time in parallel
void updateWaitingQueue(Scheduler *s){
    PCB *curr = s->waiting.head;
    while(curr != NULL){
        PCB *next = curr->next;
        curr->io_remaining--;

        if(curr->io_remaining == 0){
            removeFromQueue(&s->waiting, curr);
            curr->io_done = 1;
            curr->state = STATE_READY;
            enqueue(&s->ready, curr);
            printf("[Time %d] PID %d (%s) I/O Completed -> READY\n", s->clock + 1, curr->pid, curr->name);
        }
        curr = next;
    }
}

// Runs main FCFS simulation loop tick until all processes terminate
void runScheduler(Scheduler *s, KillEvent events[], int kill_Count){
    printf("\n --- Execution TimeLine --- \n");

    while(s->terminated_count < s->total_processed){
        applyKillEvents(s, events, kill_Count);
        if(s->terminated_count == s->total_processed) break;

        if(s->running == NULL && s->ready.head != NULL){
            s->running = dequeue(&s->ready);
            s->running->state = STATE_RUNNING;
        }

        PCB *p = s->running;
        if(p == NULL){
            printf("[Time %d-%d] CPU IDLE\n", s->clock, s->clock + 1);
        } else{
            p->cpu_executed++;
            printf("[TIme %d-%d] PID %d (%s) running [%d/%d] \n", s->clock, s->clock + 1, p->pid, p->name, p->cpu_executed, p->burst);
        }
        
        updateWaitingQueue(s);

        if(p != NULL){
            if(p->cpu_executed == p->burst){
                s->running = NULL;
                terminateProcess(s, p, s->clock + 1, 0);
                printf("[Time %d] PID %d (%s) TERMINATED \n", s->clock + 1, p->pid, p->name);
            } else if(!p->io_done && p->io_duration > 0 && p->cpu_executed == p->io_start){
                s->running = NULL;
                p->state = STATE_WAITING;
                p->io_remaining = p->io_duration;
                enqueue(&s->waiting, p);
                printf("[Time %d] PID %d (%s) started I/O (%d ticks) -> WAITING\n", s->clock + 1, p->pid, p->name, p->io_duration);
            }
        }
        Sleep(1000);
        s->clock++;
    }
}

// Displays Results and frees memory
void displayResults(Scheduler *s, int order_pids[]){
    while(dequeue(&s->terminated) != NULL);

    printf("\n %-6s %-12s %-5s %-5s %-15s %-12s %-8s\n", "PID", "Name", "CPU", "IO", "Status", "Turnaround", "Waiting");
    printf("---------------\n");

    for(int i=0 ; i<s->total_processed; i++){
        PCB *p = findProcess(s, order_pids[i]);
        if(p == NULL) continue;

        if(p->killed){
            printf("%-6d %-12s %-5d %-5d KILLED at %-5d %-12s %-8s\n", p->pid, p->name, p->burst, p->io_duration, p->completion_time, "-", "-");
        } else{
            int turnaround = p->completion_time;
            int waiting = turnaround - p->burst;
            printf("%-6d %-12s %-5d %-5d %-15s %-12d %-8d\n", p->pid, p->name, p->burst, p->io_duration, "OK", turnaround, waiting);
        }
        removeHashMap(s, p->pid);
        free(p);
    }
}

int main(){
    Scheduler scheduler;
    KillEvent events[MAX_EVENTS];
    int order_pids[MAX_PROCS];

    initScheduler(&scheduler);

    int proccess_count = readInt("Enter number of processes (1-100): ", 1, MAX_PROCS);
    loadProcess(&scheduler, proccess_count, order_pids);

    int kill_count = readInt("Enter number of kill events (0-100): ", 0, MAX_EVENTS);

    loadKillEvents(&scheduler, events, kill_count);

    runScheduler(&scheduler, events, kill_count);
    displayResults(&scheduler, order_pids);

    return 0;
}