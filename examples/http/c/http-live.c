#include <http/http-client.h>
#include <http/http-exchange.h>
#include <http/http-request.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <time.h>

/* Asks for the result until the client has it. An app watches the operation instead when it has other work to do. */
static polyglue_status wait_for(polyglue_token operation, polyglue_token* exchange) {
    const struct timespec tick = {0, 10000000};
    polyglue_status status = polyglue_async_take(operation, exchange, sizeof(*exchange), NULL, NULL);

    while (status == POLYGLUE_NOT_READY) {
        nanosleep(&tick, NULL);
        status = polyglue_async_take(operation, exchange, sizeof(*exchange), NULL, NULL);
    }

    return status;
}

/* Sends one GET to a public URL through the same C++ client. A network failure is reported as its own outcome, separate from the deterministic local checks. */
int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: http-live URL\n");
        return 2;
    }

    const polyglue_duration deadline = INT64_C(30000000000);
    const http_http_request request = {polyglue_text(argv[1]), polyglue_text("GET"), {NULL, 0}};
    polyglue_token client = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token exchange = POLYGLUE_TOKEN_INIT;

    if (http_http_client_create(deadline, &client, NULL) != POLYGLUE_OK) {
        fprintf(stderr, "The HTTP client could not start\n");
        return 1;
    }

    if (http_http_client_request(client, request, &operation, NULL) != POLYGLUE_OK) {
        fprintf(stderr, "The request was rejected before it started\n");
        polyglue_provider_release(client, NULL);
        return 1;
    }

    const polyglue_status received = wait_for(operation, &exchange);
    polyglue_async_operation_release(operation, NULL);
    polyglue_provider_release(client, NULL);

    if (received != POLYGLUE_OK) {
        fprintf(stderr, "Network failure: status %u reached the caller as an invocation error\n", (unsigned)received);
        return 3;
    }

    int32_t status = 0;
    http_http_exchange_status(exchange, &status, NULL);
    printf("Live HTTP status %d\n", status);
    polyglue_provider_release(exchange, NULL);
    return status >= 200 && status < 300 ? 0 : 4;
}
