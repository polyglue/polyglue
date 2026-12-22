#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "leased-plugin.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

typedef void (*plugin_function)(void);

#if defined(_WIN32)
static void* open_library(const char* path) {
    return (void*)LoadLibraryA(path);
}

static void close_library(void* library) {
    CHECK(FreeLibrary((HMODULE)library) != 0);
}

static plugin_function find_function(void* library, const char* name) {
    return (plugin_function)GetProcAddress((HMODULE)library, name);
}

static int is_loaded(const char* path) {
    HMODULE library = 0;
    return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, path, &library) != 0;
}
#else
static void* open_library(const char* path) {
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

static void close_library(void* library) {
    CHECK(dlclose(library) == 0);
}

static plugin_function find_function(void* library, const char* name) {
    plugin_function function = 0;
    void* symbol = dlsym(library, name);
    memcpy(&function, &symbol, sizeof(function));
    return function;
}

static int is_loaded(const char* path) {
    void* library = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);

    if (library != 0) {
        CHECK(dlclose(library) == 0);
    }

    return library != 0;
}
#endif

// Calls the object of a plugin through the core of the program.
static void call_object(polyglue_token object) {
    const polyglue_contract_id contract = {{12}};
    polyglue_provider_call call;
    CHECK(polyglue_provider_enter(object, contract, sizeof(leased_table), &call, 0) == POLYGLUE_OK);
    int32_t answer = 0;
    CHECK(((const leased_table*)call.table)->answer(call.cookie, &answer, 0) == POLYGLUE_OK && answer == 42);
    CHECK(polyglue_provider_leave(call.pin, 0) == POLYGLUE_OK);
}

// An embedded plugin carries a core, which stays loaded for the process once an attachment used it, so an early unload leaves its code and its other callers working.
static void check_embedded(const char* path) {
    leased_report report = {0, 0};
    polyglue_token none = POLYGLUE_TOKEN_INIT;
    polyglue_token attachment = POLYGLUE_TOKEN_INIT;
    polyglue_token object = POLYGLUE_TOKEN_INIT;
    void* library = open_library(path);
    CHECK(library != 0);
    const leased_open open = (leased_open)find_function(library, "plugin_open");
    const leased_close close = (leased_close)find_function(library, "plugin_close");
    CHECK(open(0, none, &report, &attachment, &object) == POLYGLUE_OK);
    close_library(library);
    CHECK(is_loaded(path));
    CHECK(close(attachment, object) == POLYGLUE_OK);
    CHECK(report.providersDestroyed == 1 && report.executorsDestroyed == 1);
    CHECK(is_loaded(path));
}

// Two plugins attach to the core of the program and are unloaded at once. Each stays loaded until its own attachment is released, and releasing one leaves the other working.
static void check_one_core(const polyglue_bootstrap_table* table, const char* const paths[2]) {
    leased_report reports[2] = {{0, 0}, {0, 0}};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token attachments[2] = {POLYGLUE_TOKEN_INIT, POLYGLUE_TOKEN_INIT};
    polyglue_token objects[2] = {POLYGLUE_TOKEN_INIT, POLYGLUE_TOKEN_INIT};
    CHECK(polyglue_context_open(0, &context, 0) == POLYGLUE_OK);

    for (int index = 0; index < 2; index++) {
        void* library = open_library(paths[index]);
        CHECK(library != 0);
        const leased_open open = (leased_open)find_function(library, "plugin_open");
        CHECK(open(table, context, &reports[index], &attachments[index], &objects[index]) == POLYGLUE_OK);
        close_library(library);
        CHECK(is_loaded(paths[index]));
        call_object(objects[index]);
    }

    // A closing attachment still owns an object, so its library stays until the object and then the attachment are released.
    CHECK(polyglue_attachment_close(attachments[0], 0) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_attachment_release(attachments[0], 0) == POLYGLUE_DRAIN_PENDING && is_loaded(paths[0]));
    CHECK(polyglue_provider_release(objects[0], 0) == POLYGLUE_OK && reports[0].providersDestroyed == 1);
    CHECK(reports[0].executorsDestroyed == 0 && is_loaded(paths[0]));
    CHECK(polyglue_attachment_release(attachments[0], 0) == POLYGLUE_OK && reports[0].executorsDestroyed == 1);
    CHECK(!is_loaded(paths[0]));

    CHECK(is_loaded(paths[1]) && reports[1].providersDestroyed == 0 && reports[1].executorsDestroyed == 0);
    call_object(objects[1]);
    CHECK(polyglue_provider_release(objects[1], 0) == POLYGLUE_OK);
    CHECK(polyglue_attachment_close(attachments[1], 0) == POLYGLUE_OK && polyglue_attachment_release(attachments[1], 0) == POLYGLUE_OK);
    CHECK(reports[1].providersDestroyed == 1 && reports[1].executorsDestroyed == 1 && !is_loaded(paths[1]));
    CHECK(polyglue_context_close(context, 0) == POLYGLUE_OK && polyglue_context_release(context, 0) == POLYGLUE_OK);
}

int main(int argc, char** argv) {
    CHECK(argc == 4);
    const char* const paths[2] = {argv[2], argv[3]};
    const polyglue_bootstrap_table* table = 0;

    if (strcmp(argv[1], "embedded") == 0) {
        check_embedded(paths[0]);
        return 0;
    }

    // Only a borrowed plugin needs the table, because a shared plugin links the core of the program.
    if (strcmp(argv[1], "borrowed") == 0) {
        CHECK(polyglue_bootstrap(POLYGLUE_ABI_VERSION, &table) == POLYGLUE_OK);
    }

    check_one_core(table, paths);
    return 0;
}
