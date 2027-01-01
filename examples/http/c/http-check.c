#include <http/http-client.h>
#include <http/http-exchange.h>
#include <http/http-header.h>
#include <http/http-request.h>
#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/service.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

#define MILLISECONDS ((polyglue_duration)1000000)

typedef struct Call {
    polyglue_token operation;
    atomic_int ended;
} Call;

typedef struct Text {
    char data[512];
    size_t size;
} Text;

typedef struct Client {
    polyglue_token context;
    polyglue_token owner;
    char base[64];
} Client;

/* It runs on the socket thread of the client, so it only marks the call. */
static void mark_ended(void* data) {
    atomic_int* ended = data;
    atomic_store(ended, 1);
}

/* The caller owns the call that the mark belongs to. */
static void keep_mark(void* data) {
    (void)data;
}

static void start(const Client* client, http_http_request request, Call* call) {
    CHECK(http_http_client_request(client->owner, request, &call->operation, NULL) == POLYGLUE_OK);
    polyglue_notification notification = {&call->ended, mark_ended, keep_mark};
    CHECK(polyglue_async_watch(call->operation, &notification, NULL) == POLYGLUE_OK);
}

static void start_with_body(const Client* client, http_http_request request, const char* body, Call* call) {
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_data_copy(client->context, polyglue_text(body), &data, NULL) == POLYGLUE_OK);
    CHECK(http_http_client_send(client->owner, request, data, &call->operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_release(data, NULL) == POLYGLUE_OK);
    polyglue_notification notification = {&call->ended, mark_ended, keep_mark};
    CHECK(polyglue_async_watch(call->operation, &notification, NULL) == POLYGLUE_OK);
}

/* The caller keeps a heartbeat while it waits. A positive count shows the start returned at once and the caller stayed responsive while the request ran. */
static unsigned wait_for(Call* call) {
    const struct timespec tick = {0, 1000000};
    unsigned beats = 0;

    while (!atomic_load(&call->ended)) {
        beats += 1;
        nanosleep(&tick, NULL);
    }

    return beats;
}

static polyglue_status finish(const Call* call, polyglue_token* exchange) {
    const polyglue_status status = polyglue_async_take(call->operation, exchange, sizeof(*exchange), NULL, NULL);
    CHECK(polyglue_async_operation_release(call->operation, NULL) == POLYGLUE_OK);
    return status;
}

static polyglue_status append_text(void* cookie, polyglue_bytes_view view) {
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

static http_http_request request_of(const char* url, const char* method, const http_http_header* headers, uint64_t count) {
    return (http_http_request){polyglue_text(url), polyglue_text(method), {headers, count}};
}

static void url_of(const Client* client, const char* path, char* url, size_t size) {
    snprintf(url, size, "%s%s", client->base, path);
}

static int32_t status_of(polyglue_token exchange) {
    int32_t status = 0;
    CHECK(http_http_exchange_status(exchange, &status, NULL) == POLYGLUE_OK);
    return status;
}

static Text body_of(polyglue_token exchange) {
    Text text = {{0}, 0};
    polyglue_token body = POLYGLUE_TOKEN_INIT;
    CHECK(http_http_exchange_body(exchange, &body, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_read(body, append_text, &text, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_release(body, NULL) == POLYGLUE_OK);
    return text;
}

/* Joins every value of the named header with commas, in arrival order, and returns how many fields had that name. */
static unsigned header_of(polyglue_token exchange, const char* name, Text* joined) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_list headers;
    unsigned found = 0;
    CHECK(http_http_exchange_headers(exchange, &headers, &owner, NULL) == POLYGLUE_OK);
    const http_http_header* fields = headers.items;

    for (uint64_t index = 0; index < headers.count; ++index) {
        const http_http_header field = fields[index];

        if (field.name.size != strlen(name) || memcmp(field.name.data, name, strlen(name)) != 0) {
            continue;
        }

        if (found > 0) {
            CHECK(append_text(joined, polyglue_text(",")) == POLYGLUE_OK);
        }

        CHECK(append_text(joined, field.value) == POLYGLUE_OK);
        found += 1;
    }

    polyglue_value_clear(&owner);
    return found;
}

/* Runs one request to completion and returns its exchange, which the caller releases. */
static polyglue_token expect_response(const Client* client, const char* path, const char* method, const char* body, unsigned* beats) {
    char url[128];
    url_of(client, path, url, sizeof(url));
    const http_http_request request = request_of(url, method, NULL, 0);
    Call call = {0};

    if (body) {
        start_with_body(client, request, body, &call);
    } else {
        start(client, request, &call);
    }

    const unsigned waited = wait_for(&call);

    if (beats) {
        *beats = waited;
    }

    polyglue_token exchange = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = finish(&call, &exchange);

    if (status != POLYGLUE_OK) {
        fprintf(stderr, "%s %s failed with status %u\n", method, path, (unsigned)status);
    }

    CHECK(status == POLYGLUE_OK);
    return exchange;
}

static polyglue_status expect_failure(const Client* client, http_http_request request) {
    Call call = {0};
    polyglue_token exchange = POLYGLUE_TOKEN_INIT;
    start(client, request, &call);
    wait_for(&call);
    return finish(&call, &exchange);
}

static Client client_of(polyglue_token context, const char* port, polyglue_duration deadline) {
    Client client = {context, POLYGLUE_TOKEN_INIT, {0}};
    snprintf(client.base, sizeof(client.base), "http://127.0.0.1:%s", port);
    CHECK(http_http_client_create(deadline, &client.owner, NULL) == POLYGLUE_OK);
    return client;
}

static void check_responses(const Client* client) {
    polyglue_token exchange = expect_response(client, "/hello", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 200);
    CHECK(strcmp(body_of(exchange).data, "hello") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    unsigned beats = 0;
    exchange = expect_response(client, "/delay", "GET", NULL, &beats);
    CHECK(beats > 0 && strcmp(body_of(exchange).data, "late") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    exchange = expect_response(client, "/chunks", "GET", NULL, NULL);
    CHECK(strcmp(body_of(exchange).data, "hello, chunks") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    Text cookies = {{0}, 0};
    exchange = expect_response(client, "/cookies", "GET", NULL, NULL);
    CHECK(header_of(exchange, "Set-Cookie", &cookies) == 2 && strcmp(cookies.data, "a=1,b=2") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    exchange = expect_response(client, "/empty", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 200 && body_of(exchange).size == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    exchange = expect_response(client, "/missing", "GET", NULL, NULL);
    CHECK(status_of(exchange) == 404 && strcmp(body_of(exchange).data, "missing") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);
}

static void check_bodies(const Client* client) {
    Text presence = {{0}, 0};
    polyglue_token exchange = expect_response(client, "/echo", "POST", NULL, NULL);
    CHECK(header_of(exchange, "X-Body", &presence) == 1 && strcmp(presence.data, "absent") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    Text empty = {{0}, 0};
    exchange = expect_response(client, "/echo", "POST", "", NULL);
    CHECK(header_of(exchange, "X-Body", &empty) == 1 && strcmp(empty.data, "present") == 0 && body_of(exchange).size == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);

    exchange = expect_response(client, "/echo", "PUT", "ping", NULL);
    CHECK(strcmp(body_of(exchange).data, "ping") == 0);
    CHECK(polyglue_provider_release(exchange, NULL) == POLYGLUE_OK);
}

static void check_failures(const Client* client, const char* port) {
    char url[128];
    url_of(client, "/disconnect", url, sizeof(url));
    CHECK(expect_failure(client, request_of(url, "GET", NULL, 0)) == POLYGLUE_PROVIDER_FAILED);
    CHECK(expect_failure(client, request_of("https://127.0.0.1/hello", "GET", NULL, 0)) == POLYGLUE_INVALID_ARGUMENT);

    const http_http_header header = {polyglue_text("X-Bad"), polyglue_text("one\r\nInjected: two")};
    url_of(client, "/hello", url, sizeof(url));
    CHECK(expect_failure(client, request_of(url, "GET", &header, 1)) == POLYGLUE_INVALID_ARGUMENT);

    const Client hurried = client_of(client->context, port, 200 * MILLISECONDS);
    url_of(client, "/stall", url, sizeof(url));
    CHECK(expect_failure(&hurried, request_of(url, "GET", NULL, 0)) == POLYGLUE_DEADLINE_EXCEEDED);
    CHECK(polyglue_provider_release(hurried.owner, NULL) == POLYGLUE_OK);

    Call cancelled = {0};
    polyglue_token exchange = POLYGLUE_TOKEN_INIT;
    start(client, request_of(url, "GET", NULL, 0), &cancelled);
    CHECK(polyglue_async_cancel(cancelled.operation, NULL) == POLYGLUE_OK);
    wait_for(&cancelled);
    CHECK(finish(&cancelled, &exchange) == POLYGLUE_CANCELLED);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: http-check PORT\n");
        return 2;
    }

    polyglue_token context = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    const Client client = client_of(context, argv[1], 5000 * MILLISECONDS);
    CHECK(http_http_client_create(0, &(polyglue_token){0}, NULL) == POLYGLUE_INVALID_ARGUMENT);

    check_responses(&client);
    check_bodies(&client);
    check_failures(&client, argv[1]);

    CHECK(polyglue_provider_release(client.owner, NULL) == POLYGLUE_OK);
    puts("C HTTP client checks passed");
    return 0;
}
