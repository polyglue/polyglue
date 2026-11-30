#ifndef POLYGLUE_REGISTRY_H
#define POLYGLUE_REGISTRY_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_REGISTRATION_REJECT 0u
#define POLYGLUE_REGISTRATION_REPLACE 1u
#define POLYGLUE_REGISTRATION_SCOPED_OVERRIDE 2u
#define POLYGLUE_LOOKUP_FIXED 0u
#define POLYGLUE_LOOKUP_DYNAMIC 1u
#define POLYGLUE_MAX_SERVICE_IDENTITY_BYTES UINT64_C(512)

/* A service key names one interface in a registry: its logical identity, such as network.HttpClient, with its contract and table size. */
typedef struct polyglue_service_key {
    polyglue_bytes_view identity;
    polyglue_contract_id contract;
    uint32_t table_size;
} polyglue_service_key;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_select_default(polyglue_token scope, polyglue_token* selection);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_clear_default(polyglue_token selection);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_global(polyglue_token* registry);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_default(polyglue_token scope, polyglue_token* registry);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_create(polyglue_token scope, polyglue_token* registry);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_close(polyglue_token registry);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_release(polyglue_token registry);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_register(polyglue_token registry, polyglue_service_key key, polyglue_token provider, uint32_t policy, polyglue_token* registration);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_unregister(polyglue_token registration);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registration_release(polyglue_token registration);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_get(polyglue_token registry, polyglue_service_key key, uint32_t mode, polyglue_token* owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_registry_contains(polyglue_token registry, polyglue_service_key key, uint8_t* present);

#ifdef __cplusplus
}
#endif

#endif
