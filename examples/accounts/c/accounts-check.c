#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "repository.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

/* One finished call: how often its completion ran, its status and the result it handed over. */
typedef struct Outcome {
    unsigned calls;
    polyglue_status status;
    repository_result_11_domain_user_login_error_owned login;
    repository_optional_domain_user_owned found;
    repository_list_domain_user_owned users;
    domain_user_owned saved;
    int64_t count;
    uint8_t flag;
} Outcome;

typedef struct TextMatch {
    const char *expected;
    int equal;
} TextMatch;

static polyglue_status POLYGLUE_CALL compare_text(void *cookie, polyglue_bytes_view view) {
    TextMatch *match = cookie;
    const size_t length = strlen(match->expected);
    match->equal = view.size == length && memcmp(view.data, match->expected, length) == 0;
    return POLYGLUE_OK;
}

static int text_equals(polyglue_token owner, const char *expected) {
    TextMatch match = {expected, 0};
    CHECK(polyglue_value_read(owner, POLYGLUE_VALUE_UTF8, compare_text, &match, NULL) == POLYGLUE_OK);
    return match.equal;
}

static polyglue_bytes_view text(const char *value) {
    const polyglue_bytes_view view = {(const uint8_t *)value, strlen(value)};
    return view;
}

static void POLYGLUE_CALL logged_in(void *user, polyglue_status status, repository_result_11_domain_user_login_error_owned *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->login = *result;
    }
}

static void POLYGLUE_CALL found_user(void *user, polyglue_status status, repository_optional_domain_user_owned *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->found = *result;
    }
}

static void POLYGLUE_CALL listed_users(void *user, polyglue_status status, repository_list_domain_user_owned *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->users = *result;
    }
}

static void POLYGLUE_CALL saved_user(void *user, polyglue_status status, domain_user_owned *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->saved = *result;
    }
}

static void POLYGLUE_CALL counted(void *user, polyglue_status status, int64_t *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;
    outcome->count = result ? *result : -1;
}

static void POLYGLUE_CALL answered(void *user, polyglue_status status, uint8_t *result, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;
    outcome->flag = result ? *result : 0;
}

static void POLYGLUE_CALL cleared(void *user, polyglue_status status, const polyglue_error_details *details) {
    (void)details;
    Outcome *outcome = user;
    outcome->calls += 1;
    outcome->status = status;
}

/* The C++ implementation completes every operation before its start returns, so each completion has already run once with success. */
static void finished(const Outcome *outcome) {
    CHECK(outcome->calls == 1 && outcome->status == POLYGLUE_OK);
}

static int64_t count_users(polyglue_token context, polyglue_token repository) {
    Outcome outcome = {0};
    CHECK(repository_user_repository_count_start_completion(context, repository, counted, &outcome) == POLYGLUE_OK);
    finished(&outcome);
    return outcome.count;
}

static uint8_t user_exists(polyglue_token context, polyglue_token repository, int64_t id) {
    Outcome outcome = {0};
    CHECK(repository_user_repository_exists_start_completion(context, repository, id, answered, &outcome) == POLYGLUE_OK);
    finished(&outcome);
    return outcome.flag;
}

static uint8_t remove_user(polyglue_token context, polyglue_token repository, int64_t id) {
    Outcome outcome = {0};
    CHECK(repository_user_repository_remove_start_completion(context, repository, id, answered, &outcome) == POLYGLUE_OK);
    finished(&outcome);
    return outcome.flag;
}

static void clear_users(polyglue_token context, polyglue_token repository) {
    Outcome outcome = {0};
    CHECK(repository_user_repository_delete_all_start_completion(context, repository, cleared, &outcome) == POLYGLUE_OK);
    finished(&outcome);
}

/* The work a thread the app creates does: it counts the users in the shared repository. */
typedef struct Worker {
    polyglue_token context;
    polyglue_token repository;
    int64_t counted;
} Worker;

static void *count_on_worker(void *argument) {
    Worker *worker = argument;
    worker->counted = count_users(worker->context, worker->repository);
    return NULL;
}

/* Signs in and works through every repository operation from C, through the generated C header and the C++ implementation. */
int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token auth = POLYGLUE_TOKEN_INIT;
    polyglue_token repository = POLYGLUE_TOKEN_INIT;
    /* Static operations return objects of the process runtime, so their async calls start in that context, which the process owns. */
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(repository_auth_create(&auth, NULL) == POLYGLUE_OK);

    Outcome signedIn = {0};
    CHECK(repository_auth_login_start_completion(context, auth, text("ana"), text("correct-horse"), logged_in, &signedIn) == POLYGLUE_OK);
    finished(&signedIn);
    const domain_user_owned *ana = &signedIn.login.payload.success;
    CHECK(signedIn.login.tag == 0 && ana->id == 1 && text_equals(ana->name, "Ana") && ana->email.present && text_equals(ana->email.value, "ana@example.com") && ana->loggedIn && ana->status == DOMAIN_USER_STATUS_ACTIVE);

    Outcome refused = {0};
    CHECK(repository_auth_login_start_completion(context, auth, text("ana"), text("wrong"), logged_in, &refused) == POLYGLUE_OK);
    finished(&refused);
    CHECK(refused.login.tag == 1 && refused.login.payload.failure == REPOSITORY_LOGIN_ERROR_INVALID_CREDENTIALS);
    repository_result_11_domain_user_login_error_owned_clear(&refused.login);

    CHECK(repository_user_repository_shared(&repository, NULL) == POLYGLUE_OK);
    clear_users(context, repository);
    CHECK(count_users(context, repository) == 0);

    const domain_user anaView = {1, text("Ana"), {1, text("ana@example.com")}, 1, DOMAIN_USER_STATUS_ACTIVE};
    Outcome saved = {0};
    CHECK(repository_user_repository_save_start_completion(context, repository, anaView, saved_user, &saved) == POLYGLUE_OK);
    finished(&saved);
    CHECK(saved.saved.id == 1 && text_equals(saved.saved.name, "Ana") && saved.saved.loggedIn);
    domain_user_owned_clear(&saved.saved);
    repository_result_11_domain_user_login_error_owned_clear(&signedIn.login);

    const domain_user others[] = {{2, text("Bruno"), {0, {NULL, 0}}, 0, DOMAIN_USER_STATUS_ACTIVE}, {3, text("Carla"), {1, text("carla@example.com")}, 0, DOMAIN_USER_STATUS_BLOCKED}};
    const repository_list_domain_user list = {others, 2};
    Outcome savedAll = {0};
    CHECK(repository_user_repository_save_all_start_completion(context, repository, list, listed_users, &savedAll) == POLYGLUE_OK);
    finished(&savedAll);
    CHECK(savedAll.users.count == 2 && text_equals(savedAll.users.items[1].name, "Carla"));
    repository_list_domain_user_owned_clear(&savedAll.users);
    CHECK(count_users(context, repository) == 3);

    Outcome all = {0};
    CHECK(repository_user_repository_find_all_start_completion(context, repository, listed_users, &all) == POLYGLUE_OK);
    finished(&all);
    CHECK(all.users.count == 3);
    repository_list_domain_user_owned_clear(&all.users);

    Outcome blocked = {0};
    CHECK(repository_user_repository_find_by_status_start_completion(context, repository, DOMAIN_USER_STATUS_BLOCKED, listed_users, &blocked) == POLYGLUE_OK);
    finished(&blocked);
    CHECK(blocked.users.count == 1 && text_equals(blocked.users.items[0].name, "Carla"));
    repository_list_domain_user_owned_clear(&blocked.users);

    Outcome bruno = {0};
    CHECK(repository_user_repository_find_by_id_start_completion(context, repository, 2, found_user, &bruno) == POLYGLUE_OK);
    finished(&bruno);
    CHECK(bruno.found.present && text_equals(bruno.found.value.name, "Bruno") && !bruno.found.value.email.present && !bruno.found.value.loggedIn && bruno.found.value.status == DOMAIN_USER_STATUS_ACTIVE);
    repository_optional_domain_user_owned_clear(&bruno.found);

    Outcome missing = {0};
    CHECK(repository_user_repository_find_by_id_start_completion(context, repository, 9, found_user, &missing) == POLYGLUE_OK);
    finished(&missing);
    CHECK(!missing.found.present);
    repository_optional_domain_user_owned_clear(&missing.found);

    CHECK(user_exists(context, repository, 3));
    CHECK(remove_user(context, repository, 3));
    CHECK(!remove_user(context, repository, 3));
    CHECK(!user_exists(context, repository, 3));
    clear_users(context, repository);
    CHECK(count_users(context, repository) == 0);

    /* A thread the app creates starts calls on the same objects, and its completions run there. */
    Worker worker = {context, repository, -1};
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, count_on_worker, &worker) == 0);
    CHECK(pthread_join(thread, NULL) == 0);
    CHECK(worker.counted == 0);

    CHECK(polyglue_provider_release(repository, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(auth, NULL) == POLYGLUE_OK);
    puts("C accounts passed");
    return 0;
}
