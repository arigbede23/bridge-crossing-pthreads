/*
 * Name: Adedayo Arigbede
 * Bridge Crossing Simulator
 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

/* ============================
   Data Structures
   ============================ */

typedef struct pmstr {
    int vehicle_id;        // Unique vehicle ID
    int vehicle_type;      // 1 = car, 0 = truck
    int direction;         // 0 = north, 1 = south
    struct pmstr *next;    // Linked list pointer
} pmstr_t;

/* ============================
   Global Synchronization
   ============================ */

pthread_mutex_t lock;
pthread_cond_t CarNorthMovable, CarSouthMovable;
pthread_cond_t TruckNorthMovable, TruckSouthMovable;

/* ============================
   Global State
   ============================ */

// Linked lists
pmstr_t *pw = NULL;   // waiting list
pmstr_t *pm = NULL;   // moving list

// Counters
int waitingcarnorth = 0, waitingcarsouth = 0;
int waitingtrucknorth = 0, waitingtrucksouth = 0;
int movingcar = 0, movingtruck = 0;
int currentmovingdir = -1;   // -1 = none, 0 = north, 1 = south

/* ============================
   Linked List Helpers
   ============================ */

void waitinglistinsert(int id, int type, int dir) {
    pmstr_t *n = malloc(sizeof(pmstr_t));
    n->vehicle_id = id;
    n->vehicle_type = type;
    n->direction = dir;
    n->next = pw;
    pw = n;
}

void movinglistinsert(int id, int type, int dir) {
    pmstr_t *n = malloc(sizeof(pmstr_t));
    n->vehicle_id = id;
    n->vehicle_type = type;
    n->direction = dir;
    n->next = pm;
    pm = n;
}

void waitinglistdelete(int id) {
    pmstr_t **p = &pw;
    while (*p) {
        if ((*p)->vehicle_id == id) {
            pmstr_t *tmp = *p;
            *p = (*p)->next;
            free(tmp);
            return;
        }
        p = &(*p)->next;
    }
}

void movinglistdelete(int id) {
    pmstr_t **p = &pm;
    while (*p) {
        if ((*p)->vehicle_id == id) {
            pmstr_t *tmp = *p;
            *p = (*p)->next;
            free(tmp);
            return;
        }
        p = &(*p)->next;
    }
}

/* ============================
   Printing Helpers
   ============================ */

void printmoving() {
    pmstr_t *p = pm;
    fprintf(stderr, "Vehicles on the bridge: [");
    while (p) {
        fprintf(stderr, "%s #%d,",
            p->vehicle_type ? "Car" : "Truck", p->vehicle_id);
        p = p->next;
    }
    fprintf(stderr, "]\n");
    fprintf(stderr, "Now %d cars are moving.\n", movingcar);
    fprintf(stderr, "Now %d trucks are moving.\n", movingtruck);
}

void printwaiting() {
    pmstr_t *p = pw;
    fprintf(stderr, "Waiting northbound: [");
    for (p = pw; p; p = p->next)
        if (p->direction == 0)
            fprintf(stderr, "%s #%d,",
                p->vehicle_type ? "Car" : "Truck", p->vehicle_id);
    fprintf(stderr, "]\n");

    fprintf(stderr, "Waiting southbound: [");
    for (p = pw; p; p = p->next)
        if (p->direction == 1)
            fprintf(stderr, "%s #%d,",
                p->vehicle_type ? "Car" : "Truck", p->vehicle_id);
    fprintf(stderr, "]\n");
}

/* ============================
   Arrival Function
   ============================ */

void vehicle_arrival(pmstr_t *v) {
    if (v->vehicle_type)
        v->direction ? waitingcarsouth++ : waitingcarnorth++;
    else
        v->direction ? waitingtrucksouth++ : waitingtrucknorth++;

    waitinglistinsert(v->vehicle_id, v->vehicle_type, v->direction);

    fprintf(stderr, "%s #%d (%sbound) arrived.\n",
        v->vehicle_type ? "Car" : "Truck",
        v->vehicle_id,
        v->direction ? "south" : "north");
}

/* ============================
   Thread Routine
   ============================ */

void *vehicle_routine(void *arg) {
    pmstr_t *v = (pmstr_t *)arg;

    pthread_mutex_lock(&lock);

    if (v->vehicle_type) {
        /* CAR LOGIC */
        while (movingtruck > 0 || movingcar >= 3 ||
              (movingcar > 0 && currentmovingdir != v->direction) ||
              (waitingtrucknorth > 0 || waitingtrucksouth > 0)) {

            if (v->direction == 0)
                pthread_cond_wait(&CarNorthMovable, &lock);
            else
                pthread_cond_wait(&CarSouthMovable, &lock);
        }

        waitinglistdelete(v->vehicle_id);
        v->direction ? waitingcarsouth-- : waitingcarnorth--;
        movingcar++;
        currentmovingdir = v->direction;
        movinglistinsert(v->vehicle_id, v->vehicle_type, v->direction);

        fprintf(stderr, "Car #%d is crossing.\n", v->vehicle_id);

    } else {
        /* TRUCK LOGIC */
        while (movingtruck > 0 || movingcar > 0 ||
              (waitingtrucknorth > 0 && waitingtrucksouth > 0 &&
               currentmovingdir != v->direction)) {

            if (v->direction == 0)
                pthread_cond_wait(&TruckNorthMovable, &lock);
            else
                pthread_cond_wait(&TruckSouthMovable, &lock);
        }

        waitinglistdelete(v->vehicle_id);
        v->direction ? waitingtrucksouth-- : waitingtrucknorth--;
        movingtruck++;
        currentmovingdir = v->direction;
        movinglistinsert(v->vehicle_id, v->vehicle_type, v->direction);

        fprintf(stderr, "Truck #%d is crossing.\n", v->vehicle_id);
    }

    printmoving();
    printwaiting();

    pthread_mutex_unlock(&lock);

    sleep(2);  // simulate crossing time

    pthread_mutex_lock(&lock);

    if (v->vehicle_type) movingcar--;
    else movingtruck--;

    movinglistdelete(v->vehicle_id);

    fprintf(stderr, "%s #%d exited the bridge.\n",
        v->vehicle_type ? "Car" : "Truck", v->vehicle_id);

    /* SIGNAL NEXT VEHICLE */
    if (waitingtrucknorth > 0 || waitingtrucksouth > 0) {
        if (waitingtrucknorth > 0 &&
           (currentmovingdir == 0 || waitingtrucksouth == 0))
            pthread_cond_signal(&TruckNorthMovable);
        else
            pthread_cond_signal(&TruckSouthMovable);
    } else {
        if (waitingcarnorth > 0 &&
           (currentmovingdir == 0 || waitingcarsouth == 0))
            pthread_cond_signal(&CarNorthMovable);
        else
            pthread_cond_signal(&CarSouthMovable);
    }

    pthread_mutex_unlock(&lock);

    free(v);
    return NULL;
}

/* ============================
   MAIN FUNCTION
   ============================ */

int main(void) {
    pthread_t vehicles[20];

    pthread_mutex_init(&lock, NULL);
    pthread_cond_init(&CarNorthMovable, NULL);
    pthread_cond_init(&CarSouthMovable, NULL);
    pthread_cond_init(&TruckNorthMovable, NULL);
    pthread_cond_init(&TruckSouthMovable, NULL);

    srand(time(NULL));

    for (int i = 0; i < 20; i++) {
        pmstr_t *v = malloc(sizeof(pmstr_t));
        v->vehicle_id = i;
        v->vehicle_type = 1;            // cars only (easy test)
        v->direction = rand() % 2;      // random direction

        vehicle_arrival(v);
        pthread_create(&vehicles[i], NULL, vehicle_routine, v);
    }

    for (int i = 0; i < 20; i++)
        pthread_join(vehicles[i], NULL);

    fprintf(stderr, "All threads are done!\n");
    fprintf(stderr, "Finished execution.\n");

    return 0;
}
