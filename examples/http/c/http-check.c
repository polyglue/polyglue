#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

#define MILLISECONDS ((polyglue_duration)1000000)

typedef struct Outcome {
    pthread_mutex_t lock;
    pthread_cond_t ready;
    int done;
    polyglue_status status;
    polyglue_token exchange;
} Outcome;

typedef struct Text {
    char data[512];
    size_t size;
} Text;

typedef struct Client {
    polyglue_token context;
    polyglue_token owner;
    char base[64];
} Client;

static void outcome_init(Outcome* outcome) {
    memset(outcome, 0, sizeof(*outcome));
    CHECK(pthread_mutex_init(&outcome->lock, NULL) == 0);
    CHECK(pthread_cond_init(&outcome->ready, NULL) == 0);
}

static void outcome_destroy(Outcome* outcome) {
    pthread_cond_destroy(&outcome->ready);
    pthread_mutex_destroy(&outcome->lock);
}

/* The completion runs on the provider's socket thread, so it only records the result and wakes the caller. */
static void POLYGLUE_CALL finished(void* user, polyglue_status status, polyglue_token* result) {
    Outcome* outcome = user;
    pthread_mutex_lock(&outcome->lock);
    outcome->status = status;

    if (result) {
        outcome->exchange = *result;
    }

    outcome->done = 1;
    pthread_cond_signal(&outcome->ready);
    pthread_mutex_unlock(&outcome->lock);
}

/* The caller keeps a heartbeat while it waits. A positive count shows the start returned at once and the caller stayed responsive while the request ran. */
static unsigned wait_for(Outcome* outcome) {
    const struct timespec tick = {0, 1000000};
    unsigned beats = 0;

    while (1) {
        pthread_mutex_lock(&outcome->lock);
        const int done = outcome->done;
        pthread_mutex_unlock(&outcome->lock);

        if (done) {
            return beats;
        }

        beats += 1;
        nanosleep(&tick, NULL);
    }
}

static polyglue_status POLYGLUE_CALL append_text(void* cookie, polyglue_bytes_view view) {
    Text* text = cookie;

    if (view.size == 0) {
        return POLYGLUE_OK;
    }

    if (text->size + view.size >= sizeof(text->data)) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    memcpy(text->data + text->size, view.data, (size_t)view.size);
    text->size += (size_t)view.size;
    text->data[text->size] = '\0';
    return POLYGLUE_OK;
}

static polyglue_bytes_view view_of(const char* text) {
    return (polyglue_bytes_view){(const uint8_t*)text, strlen(text)};
}

static polyglue_http_value_http_request request_of(const char* url, const char* method, const polyglue_http_value_http_header* headers, uint64_t count) {
    return (polyglue_http_value_http_request){view_of(url), view_of(method), {headers, count}};
}

static void url_of(const Client* client, const char* path, char* url, size_t size) {
    snprintf(url, size, "%s%s", client->base, path);
}

static polyglue_status fetch(const Client* client, const char* path, const char* method, const char* body, Outcome* outcome) {
    char url[128];
    url_of(client, path, url, sizeof(url));
    const polyglue_http_value_http_request request = request_of(url, method, NULL, 0);
    outcome_init(outcome);

    if (!body) {
        return polyglue_http_async_http_client_request_start_completion(client->context, client->owner, request, finished, outcome);
    }

    polyglue_token data = {0};
    CHECK(polyglue_data_copy(client->context, view_of(body), &data) == POLYGLUE_OK);
    const polyglue_status status = polyglue_http_async_http_client_send_start_completion(client->context, client->owner, request, data, finished, outcome);
    CHECK(polyglue_data_release(data) == POLYGLUE_OK);
    return status;
}

static int32_t status_of(polyglue_token exchange) {
    int32_t status = 0;
    CHECK(polyglue_http_call_http_exchange_status(exchange, &status, NULL) == POLYGLUE_OK);
    return status;
}

static Text body_of(polyglue_token exchange) {
    Text text = {{0}, 0};
    polyglue_token body = {0};
    CHECK(polyglue_http_call_http_exchange_body(exchange, &body, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_read(body, append_text, &text) == POLYGLUE_OK);
    CHECK(polyglue_data_release(body) == POLYGLUE_OK);
    return text;
}

/* Joins every value of the named header with commas, in arrival order, and returns how many fields had that name. */
static unsigned header_of(polyglue_token exchange, const char* name, Text* joined) {
    polyglue_owned_polyglue_http_list_value_http_header headers = {0};
    unsigned found = 0;
    CHECK(polyglue_http_call_http_exchange_headers(exchange, &headers, NULL) == POLYGLUE_OK);

    for (uint64_t index = 0; index < headers.count; ++index) {
        Text field = {{0}, 0};
        CHECK(polyglue_value_read(headers.items[index].name, POLYGLUE_VALUE_UTF8, append_text, &field) == POLYGLUE_OK);

        if (strcmp(field.data, name) != 0) {
            continue;
        }

        if (found > 0) {
            CHECK(append_text(joined, view_of(",")) == POLYGLUE_OK);
        }

        CHECK(polyglue_value_read(headers.items[index].value, POLYGLUE_VALUE_UTF8, append_text, joined) == POLYGLUE_OK);
        found += 1;
    }

    polyglue_owned_polyglue_http_list_value_http_header_clear(&headers);
    return found;
}

/* Runs one request to completion and returns its exchange, which the caller releases. */
static polyglue_token expect_response(const Client* client, const char* path, const char* method, const char* body, unsigned* beats) {
    Outcome outcome;
    CHECK(fetch(client, path, method, body, &outcome) == POLYGLUE_OK);
    const unsigned waited = wait_for(&outcome);

    if (beats) {
        *beats = waited;
    }

    if (outcome.status != POLYGLUE_OK) {
        fprintf(stderr, "%s %s failed with status %u\n", method, path, (unsigned)outcome.status);
    }

    CHECK(outcome.status == POLYGLUE_OK);
    const polyglue_token exchange = outcome.exchange;
    outcome_destroy(&outcome);
    return exchange;
}

static polyglue_status expect_failure(const Client* client, const char* path) {
    Outcome outcome;
    CHECK(fetch(client, path, "GET", NULL, &outcome) == POLYGLUE_OK);
    wait_for(&outcome);
    const polyglue_status status = outcome.status;
    outcome_destroy(&outcome);
    return status;
}

static Client client_of(polyglue_token context, const char* port, polyglue_duration deadline) {
    Client client = {context, {{0, 0}, 0, 0}, {0}};
    snprintf(client.base, sizeof(client.base), "http://127.0.0.1:%s", port);
    CHECK(polyglue_http_static_http_client_create(deadline, &client.owner, NULL) == POLYGLUE_OK);
    return client;
}

static void check_responses(const Client* client) {
    polyglue_token exchange = expect_response(client, "/hello", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 200);
    CHECK(strcmp(body_of(exchange).data, "hello") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    unsigned beats = 0;
    exchange = expect_response(client, "/delay", "GET", NULL, &beats);
    CHECK(beats > 0 && strcmp(body_of(exchange).data, "late") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    exchange = expect_response(client, "/chunks", "GET", NULL, NULL);
    CHECK(strcmp(body_of(exchange).data, "hello, chunks") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    Text cookies = {{0}, 0};
    exchange = expect_response(client, "/cookies", "GET", NULL, NULL);
    CHECK(header_of(exchange, "Set-Cookie", &cookies) == 2 && strcmp(cookies.data, "a=1,b=2") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    exchange = expect_response(client, "/empty", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 200 && body_of(exchange).size == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    exchange = expect_response(client, "/missing", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 404 && strcmp(body_of(exchange).data, "missing") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);
}

static void check_bodies(const Client* client) {
    Text presence = {{0}, 0};
    polyglue_token exchange = expect_response(client, "/echo", "POST", NULL, NULL);
    CHECK(header_of(exchange, "X-Body", &presence) == 1 && strcmp(presence.data, "absent") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    Text empty = {{0}, 0};
    exchange = expect_response(client, "/echo", "POST", "", NULL);
    CHECK(header_of(exchange, "X-Body", &empty) == 1 && strcmp(empty.data, "present") == 0 && body_of(exchange).size == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);

    exchange = expect_response(client, "/echo", "PUT", "ping", NULL);
    CHECK(strcmp(body_of(exchange).data, "ping") == 0);
    CHECK(polyglue_provider_release(exchange) == POLYGLUE_OK);
}

static void check_failures(const Client* client, polyglue_token context, const char* port) {
    CHECK(expect_failure(client, "/disconnect") == POLYGLUE_PROVIDER_FAILED);

    Outcome rejected;
    const polyglue_http_value_http_request secure = request_of("https://127.0.0.1/hello", "GET", NULL, 0);
    outcome_init(&rejected);
    CHECK(polyglue_http_async_http_client_request_start_completion(client->context, client->owner, secure, finished, &rejected) == POLYGLUE_OK);
    wait_for(&rejected);
    CHECK(rejected.status == POLYGLUE_INVALID_ARGUMENT);
    outcome_destroy(&rejected);

    Outcome injected;
    char url[128];
    url_of(client, "/hello", url, sizeof(url));
    const polyglue_http_value_http_header header = {view_of("X-Bad"), view_of("one\r\nInjected: two")};
    outcome_init(&injected);
    CHECK(polyglue_http_async_http_client_request_start_completion(client->context, client->owner, request_of(url, "GET", &header, 1), finished, &injected) == POLYGLUE_OK);
    wait_for(&injected);
    CHECK(injected.status == POLYGLUE_INVALID_ARGUMENT);
    outcome_destroy(&injected);

    Client hurried = client_of(context, port, 200 * MILLISECONDS);
    CHECK(expect_failure(&hurried, "/stall") == POLYGLUE_DEADLINE_EXCEEDED);
    CHECK(polyglue_provider_release(hurried.owner) == POLYGLUE_OK);

    Outcome cancelled;
    polyglue_token operation = {0};
    url_of(client, "/stall", url, sizeof(url));
    outcome_init(&cancelled);
    CHECK(polyglue_http_async_http_client_request_start_completion_tracked(client->context, client->owner, request_of(url, "GET", NULL, 0), finished, &cancelled, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
    wait_for(&cancelled);
    CHECK(cancelled.status == POLYGLUE_CANCELLED);
    outcome_destroy(&cancelled);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: http-check PORT\n");
        return 2;
    }

    polyglue_token context = {0};
    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    Client client = client_of(context, argv[1], 5000 * MILLISECONDS);
    CHECK(polyglue_http_static_http_client_create(0, &(polyglue_token){0}, NULL) == POLYGLUE_INVALID_ARGUMENT);

    check_responses(&client);
    check_bodies(&client);
    check_failures(&client, context, argv[1]);

    CHECK(polyglue_provider_release(client.owner) == POLYGLUE_OK);
    puts("C HTTP client checks passed");
    return 0;
}
