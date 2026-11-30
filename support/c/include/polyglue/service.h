#ifndef POLYGLUE_SERVICE_H
#define POLYGLUE_SERVICE_H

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
    uint32_t table_size;
} polyglue_service_key;

/* The process runtime is created by the first call that needs it and lives until the process ends. Its context cannot be closed. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_runtime_context(polyglue_token* context);

/* Each interface has one slot in the process runtime. The last implementation set wins and nothing is restored. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_set(polyglue_service_key key, polyglue_token provider);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_clear(polyglue_service_key key);

/* The owner resolves the current implementation at every call and is released with polyglue_provider_release. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_get(polyglue_service_key key, polyglue_token* owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_contains(polyglue_service_key key, uint8_t* present);

/* Observers receive a signal after every set, clear and notify. Signals carry no payload, never overlap for one observer and may be coalesced. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_notify(polyglue_service_key key);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_observe(polyglue_token scope, polyglue_service_key key, polyglue_notification* notification, polyglue_token* observation);

/* Closing never waits for a running signal. The notification's destroy runs once, after the last signal returns. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_service_observation_close(polyglue_token observation);

#ifdef __cplusplus
}
#endif

#endif
