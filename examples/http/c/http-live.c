#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "http.h"

typedef struct Outcome {
    pthread_mutex_t lock;
    int done;
    polyglue_status status;
    polyglue_token exchange;
} Outcome;

static void POLYGLUE_CALL finished(void* user, polyglue_status status, polyglue_token* result, const polyglue_error_details* details) {
    (void)details;
    Outcome* outcome = user;
    pthread_mutex_lock(&outcome->lock);
    outcome->status = status;

    if (result) {
        outcome->exchange = *result;
    }

    outcome->done = 1;
    pthread_mutex_unlock(&outcome->lock);
}

/* Sends one GET to a public URL through the same C++ client. A network failure is reported as its own outcome, separate from the deterministic local checks. */
int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: http-live URL\n");
        return 2;
    }

    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token client = POLYGLUE_TOKEN_INIT;
    Outcome outcome = {PTHREAD_MUTEX_INITIALIZER, 0, POLYGLUE_OK, POLYGLUE_TOKEN_INIT};
    const http_http_request request = {{(const uint8_t*)argv[1], strlen(argv[1])}, {(const uint8_t*)"GET", 3}, {NULL, 0}};
    const struct timespec tick = {0, 10000000};

    if (polyglue_runtime_context(&context, NULL) != POLYGLUE_OK || http_http_client_create((polyglue_duration)30000000000, &client, NULL) != POLYGLUE_OK) {
        fprintf(stderr, "The HTTP client could not start\n");
        return 1;
    }

    if (http_http_client_request_start_completion(context, client, request, finished, &outcome) != POLYGLUE_OK) {
        fprintf(stderr, "The request was rejected before it started\n");
        return 1;
    }

    while (1) {
        pthread_mutex_lock(&outcome.lock);
        const int done = outcome.done;
        pthread_mutex_unlock(&outcome.lock);

        if (done) {
            break;
        }

        nanosleep(&tick, NULL);
    }

    if (outcome.status != POLYGLUE_OK) {
        fprintf(stderr, "Network failure: status %u reached the caller as an invocation error\n", (unsigned)outcome.status);
        polyglue_provider_release(client, NULL);
        return 3;
    }

    int32_t status = 0;
    http_http_exchange_status(outcome.exchange, &status, NULL);
    printf("Live HTTP status %d\n", status);
    polyglue_provider_release(outcome.exchange, NULL);
    polyglue_provider_release(client, NULL);
    return status >= 200 && status < 300 ? 0 : 4;
}
