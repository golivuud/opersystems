#define _GNU_SOURCE

#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#define READER_COUNT 10

static char shared[32];
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static void *writer(void *arg)
{
    (void)arg;
    unsigned long long record = 0;

    for (;;) {
        pthread_mutex_lock(&mutex);
        snprintf(shared, sizeof shared, "%llu", ++record);
        pthread_mutex_unlock(&mutex);
        sleep(1);
    }
    return NULL;
}

static void *reader(void *arg)
{
    (void)arg;
    const long tid = (long)gettid();

    for (;;) {
        pthread_mutex_lock(&mutex);
        if (shared[0] != '\0') {
            printf("TID %ld: %s\n", tid, shared);
            fflush(stdout);
        }
        pthread_mutex_unlock(&mutex);
        sleep(1);
    }
    return NULL;
}

int main(void)
{
    pthread_t thread;

    if (pthread_create(&thread, NULL, writer, NULL) != 0) {
        fputs("Failed to create writer.\n", stderr);
        return 1;
    }

    for (int i = 0; i < READER_COUNT; ++i) {
        if (pthread_create(&thread, NULL, reader, NULL) != 0) {
            fputs("Failed to create reader.\n", stderr);
            return 1;
        }
    }

    pthread_exit(NULL);
}
