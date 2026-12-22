/* Strict C11 hides POSIX declarations such as nanosleep on Linux until the program asks for them. */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "blocking.h"

typedef struct Worker {
    polyglue_token client;
    char url[64];
    uint64_t before;
    uint64_t after;
    polyglue_status status;
    blocking_blocking_reply_owned reply;
    atomic_int done;
} Worker;

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
    const char* expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? POLYGLUE_OK : POLYGLUE_INVALID_ARGUMENT;
}

/* The application-owned worker. The blocking call runs and returns on this thread. */
static void* work(void* argument) {
    Worker* worker = argument;
    const polyglue_bytes_view url = {(const uint8_t*)worker->url, strlen(worker->url)};
    blocking_native_thread_current(&worker->before, NULL);
    worker->status = blocking_blocking_http_client_request_blocking(worker->client, url, &worker->reply, NULL);
    blocking_native_thread_current(&worker->after, NULL);
    atomic_store(&worker->done, 1);
    return NULL;
}

/* Calls the blocking client from a pthread while the main thread keeps a heartbeat, which proves the main thread never waited on the request. */
int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: worker-check PORT\n");
        return 2;
    }

    Worker worker = {0};
    uint64_t mainThread = 0;
    pthread_t thread;
    const struct timespec tick = {0, 10000000};
    int heartbeats = 0;
    snprintf(worker.url, sizeof(worker.url), "http://127.0.0.1:%s/delay", argv[1]);

    if (blocking_blocking_http_client_create(&worker.client, NULL) != POLYGLUE_OK || blocking_native_thread_current(&mainThread, NULL) != POLYGLUE_OK || pthread_create(&thread, NULL, work, &worker) != 0) {
        fprintf(stderr, "C blocking worker could not start\n");
        return 1;
    }

    while (!atomic_load(&worker.done)) {
        ++heartbeats;
        nanosleep(&tick, NULL);
    }

    pthread_join(thread, NULL);

    const int sameThread = worker.reply.thread == worker.before && worker.after == worker.before && worker.before != mainThread;
    const int passed = worker.status == POLYGLUE_OK && worker.reply.status == 200 && polyglue_value_read(worker.reply.body, POLYGLUE_VALUE_BYTES, compare, "late", NULL) == POLYGLUE_OK && sameThread && heartbeats >= 3;
    blocking_blocking_reply_owned_clear(&worker.reply);
    polyglue_provider_release(worker.client, NULL);

    if (!passed) {
        fprintf(stderr, "C blocking worker failed\n");
        return 1;
    }

    puts("C blocking worker passed");
    return 0;
}
