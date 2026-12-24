#ifndef POLYGLUE_SERVICE_H
#define POLYGLUE_SERVICE_H

#include <polyglue/error-details.h>
#include <polyglue/notification.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_MAX_SERVICE_IDENTITY_BYTES UINT64_C(512)

/* A service key names one interface: its logical identity, such as network.HttpClient, with its contract and table size. */
typedef struct polyglue_service_key {
    polyglue_bytes_view identity;
    polyglue_contract_id contract;
    uint32_t tableSize;
} polyglue_service_key;

/* The process runtime is created by the first call that needs it and lives until the process ends. Its context cannot be closed. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_runtime_context(polyglue_token* context, polyglue_error_details** details);

/* The attachment of the C and C++ code of the app in the process runtime. The first call opens it. It is the scope of the providers and observations of that code and holds the tickets the code keeps. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_runtime_attachment(polyglue_token* attachment, polyglue_error_details** details);

/* Closes the attachment of the C and C++ code: it clears the services the code set, ends its observations and waits until the other languages release its objects. POLYGLUE_DRAIN_PENDING means one is still held at the time limit, and a later call goes on waiting. The next use after the close opens a new attachment. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_runtime_attachment_close(uint64_t timeoutMilliseconds, polyglue_error_details** details);

/* Each interface has one slot in the process runtime. The last implementation set wins and nothing is restored. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_set(polyglue_service_key key, polyglue_token provider, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_clear(polyglue_service_key key, polyglue_error_details** details);

/* The owner resolves the current implementation at every call and is released with polyglue_provider_release. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_get(polyglue_service_key key, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_contains(polyglue_service_key key, uint8_t* present, polyglue_error_details** details);

/* Observers receive a signal after every set, clear and notify. Signals carry no payload, never overlap for one observer and may be coalesced. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_notify(polyglue_service_key key, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_observe(polyglue_token scope, polyglue_service_key key, polyglue_notification* notification, polyglue_token* observation, polyglue_error_details** details);

/* Closing never waits for a running signal. The notification's destroy runs once, after the last signal returns. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_observation_close(polyglue_token observation, polyglue_error_details** details);

/* The languages that create an implementation named in the IDL, such as @kotlin.implementation. */
typedef enum polyglue_service_language {
    POLYGLUE_SERVICE_LANGUAGE_KOTLIN = 1,
    POLYGLUE_SERVICE_LANGUAGE_JAVA = 2,
    POLYGLUE_SERVICE_LANGUAGE_SWIFT = 3,
    POLYGLUE_SERVICE_LANGUAGE_OBJC = 4,
    POLYGLUE_SERVICE_LANGUAGE_DART = 5,
    POLYGLUE_SERVICE_LANGUAGE_JAVASCRIPT = 6,
    POLYGLUE_SERVICE_LANGUAGE_PYTHON = 7,
    POLYGLUE_SERVICE_LANGUAGE_CSHARP = 8
} polyglue_service_language;

/* A creator builds the implementation of one service and sets it in its slot through the ordinary set call. It runs outside every runtime lock, on the thread whose call found the slot empty. */
typedef polyglue_status(POLYGLUE_CALL* polyglue_service_creator)(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details);

/* The generated glue declares each implementation named in the IDL while the app binary loads. A declaration never creates the process runtime. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_declare(polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation, polyglue_error_details** details);

/* A creator linked into the app binary, such as the one Swift and Objective-C generate, builds the implementation of its one service and sets it in its slot. It runs outside every runtime lock, on the thread whose call found the slot empty. */
typedef polyglue_status(POLYGLUE_CALL* polyglue_service_function)(polyglue_error_details** details);

/* Runs one call on the thread that must create an implementation and returns after it ran, such as the main thread for a Swift class of the main actor. */
typedef void(POLYGLUE_CALL* polyglue_service_dispatch)(polyglue_notify run, void* data);

/* The generated glue of a language whose creator is linked into the app binary declares each implementation with that creator, so no host binds one. The creation moves to the thread of the dispatch before it starts, so a call from that thread never waits for it. Without a dispatch it runs on the thread whose call found the slot empty. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_declare_function(polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation, polyglue_service_function create, polyglue_service_dispatch dispatch, polyglue_error_details** details);

/* A host binds the creator of its language once, so the first call through an empty slot of a declared service creates the implementation. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_bind_creator(uint32_t language, void* host, polyglue_service_creator create, polyglue_error_details** details);

/* A host that leaves the process, such as a Dart isolate that ends, resets each service it created, so the next call through the empty slot creates the implementation again on a host that is still running. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_reset_creation(polyglue_service_key key, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using ServiceKey = polyglue_service_key;
using ServiceLanguage = polyglue_service_language;
using ServiceCreator = polyglue_service_creator;
using ServiceFunction = polyglue_service_function;
using ServiceDispatch = polyglue_service_dispatch;
inline constexpr auto maxServiceIdentityBytes = POLYGLUE_MAX_SERVICE_IDENTITY_BYTES;
inline constexpr auto serviceLanguageKotlin = POLYGLUE_SERVICE_LANGUAGE_KOTLIN;
inline constexpr auto serviceLanguageJava = POLYGLUE_SERVICE_LANGUAGE_JAVA;
inline constexpr auto serviceLanguageSwift = POLYGLUE_SERVICE_LANGUAGE_SWIFT;
inline constexpr auto serviceLanguageObjc = POLYGLUE_SERVICE_LANGUAGE_OBJC;
inline constexpr auto serviceLanguageDart = POLYGLUE_SERVICE_LANGUAGE_DART;
inline constexpr auto serviceLanguageJavascript = POLYGLUE_SERVICE_LANGUAGE_JAVASCRIPT;
inline constexpr auto serviceLanguagePython = POLYGLUE_SERVICE_LANGUAGE_PYTHON;
inline constexpr auto serviceLanguageCsharp = POLYGLUE_SERVICE_LANGUAGE_CSHARP;

}  // namespace polyglue::abi
#endif

#endif
