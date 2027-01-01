#include <domain/User.h>
#include <domain/UserStatus.h>
#include <polyglue/async.h>
#include <pthread.h>
#include <repository/auth.h>
#include <repository/login_error.h>
#include <repository/user_repository.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int text_equals(polyglue_bytes_view value, const char* expected) {
    const size_t length = strlen(expected);
    return value.size == length && memcmp(value.data, expected, length) == 0;
}

/* The C++ implementation completes every operation before its start returns, so the result is already there. */
static void finish(polyglue_token operation, void* result, uint64_t size, polyglue_token* owner) {
    CHECK(polyglue_async_take(operation, result, size, owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
}

static polyglue_result login(polyglue_token auth, const char* username, const char* password, polyglue_token* owner) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_result result;
    CHECK(repository_auth_login(auth, polyglue_text(username), polyglue_text(password), &operation, NULL) == POLYGLUE_OK);
    finish(operation, &result, sizeof(result), owner);
    return result;
}

static int64_t count_users(polyglue_token repository) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int64_t count = -1;
    CHECK(repository_user_repository_count(repository, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &count, sizeof(count), NULL);
    return count;
}

static uint8_t user_exists(polyglue_token repository, int64_t id) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    uint8_t exists = 0;
    CHECK(repository_user_repository_exists(repository, id, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &exists, sizeof(exists), NULL);
    return exists;
}

static uint8_t remove_user(polyglue_token repository, int64_t id) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    uint8_t removed = 0;
    CHECK(repository_user_repository_remove(repository, id, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &removed, sizeof(removed), NULL);
    return removed;
}

static void clear_users(polyglue_token repository) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(repository_user_repository_delete_all(repository, &operation, NULL) == POLYGLUE_OK);
    finish(operation, NULL, 0, NULL);
}

/* The user belongs to the owner, and an unknown id has none. */
static const domain_user* find_user(polyglue_token repository, int64_t id, polyglue_token* owner) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    const domain_user* user = NULL;
    CHECK(repository_user_repository_find_by_id(repository, id, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &user, sizeof(user), owner);
    return user;
}

static void check_login(void) {
    polyglue_token auth = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(repository_auth_create(&auth, NULL) == POLYGLUE_OK);

    const polyglue_result accepted = login(auth, "ana", "correct-horse", &owner);
    const domain_user* ana = accepted.value;
    CHECK(!accepted.failed && ana->id == 1 && text_equals(ana->name, "Ana") && ana->email != NULL && text_equals(*ana->email, "ana@example.com") && ana->loggedIn && ana->status == DOMAIN_USER_STATUS_ACTIVE);
    polyglue_value_clear(&owner);

    const polyglue_result refused = login(auth, "ana", "wrong", &owner);
    CHECK(refused.failed && *(const repository_login_error*)refused.value == REPOSITORY_LOGIN_ERROR_INVALID_CREDENTIALS);
    polyglue_value_clear(&owner);
    CHECK(polyglue_provider_release(auth, NULL) == POLYGLUE_OK);
}

static void save_users(polyglue_token repository) {
    const polyglue_bytes_view anaEmail = polyglue_text("ana@example.com");
    const polyglue_bytes_view carlaEmail = polyglue_text("carla@example.com");
    const domain_user ana = {1, polyglue_text("Ana"), &anaEmail, 1, DOMAIN_USER_STATUS_ACTIVE};
    const domain_user others[] = {{2, polyglue_text("Bruno"), NULL, 0, DOMAIN_USER_STATUS_ACTIVE}, {3, polyglue_text("Carla"), &carlaEmail, 0, DOMAIN_USER_STATUS_BLOCKED}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    domain_user saved;
    CHECK(repository_user_repository_save(repository, ana, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &saved, sizeof(saved), &owner);
    CHECK(saved.id == 1 && text_equals(saved.name, "Ana") && saved.loggedIn);
    polyglue_value_clear(&owner);

    operation = (polyglue_token){0};
    polyglue_list users;
    CHECK(repository_user_repository_save_all(repository, (polyglue_list){others, 2}, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &users, sizeof(users), &owner);
    CHECK(users.count == 2 && text_equals(((const domain_user*)users.items)[1].name, "Carla"));
    polyglue_value_clear(&owner);
    CHECK(count_users(repository) == 3);
}

static void find_users(polyglue_token repository) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_list users;
    CHECK(repository_user_repository_find_all(repository, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &users, sizeof(users), &owner);
    CHECK(users.count == 3);
    polyglue_value_clear(&owner);

    operation = (polyglue_token){0};
    CHECK(repository_user_repository_find_by_status(repository, DOMAIN_USER_STATUS_BLOCKED, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &users, sizeof(users), &owner);
    CHECK(users.count == 1 && text_equals(((const domain_user*)users.items)->name, "Carla"));
    polyglue_value_clear(&owner);

    const domain_user* bruno = find_user(repository, 2, &owner);
    CHECK(bruno != NULL && text_equals(bruno->name, "Bruno") && bruno->email == NULL && !bruno->loggedIn && bruno->status == DOMAIN_USER_STATUS_ACTIVE);
    polyglue_value_clear(&owner);
    CHECK(find_user(repository, 9, &owner) == NULL);
    polyglue_value_clear(&owner);
}

/* The work a thread the app creates does: it counts the users in the shared repository. */
typedef struct Worker {
    polyglue_token repository;
    int64_t counted;
} Worker;

static void* count_on_worker(void* argument) {
    Worker* worker = argument;
    worker->counted = count_users(worker->repository);
    return NULL;
}

/* Signs in and works through every repository operation from C, through the generated C headers and the C++ implementation. */
int main(void) {
    polyglue_token repository = POLYGLUE_TOKEN_INIT;
    check_login();

    CHECK(repository_user_repository_shared(&repository, NULL) == POLYGLUE_OK);
    clear_users(repository);
    CHECK(count_users(repository) == 0);
    save_users(repository);
    find_users(repository);

    CHECK(user_exists(repository, 3));
    CHECK(remove_user(repository, 3));
    CHECK(!remove_user(repository, 3));
    CHECK(!user_exists(repository, 3));
    clear_users(repository);
    CHECK(count_users(repository) == 0);

    /* A thread the app creates calls the same object. */
    Worker worker = {repository, -1};
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, count_on_worker, &worker) == 0);
    CHECK(pthread_join(thread, NULL) == 0);
    CHECK(worker.counted == 0);

    CHECK(polyglue_provider_release(repository, NULL) == POLYGLUE_OK);
    puts("C accounts passed");
    return 0;
}
