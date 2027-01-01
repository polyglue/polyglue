#ifndef VALUES_HANDOVER_H
#define VALUES_HANDOVER_H

#include "values-fixture.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Binds the C store and sets it as the store service. */
void set_c_store_service(value_fixture* fixture);

/* Sets the C++ store as the store service and calls it from C. */
void check_cpp_store_from_c(void);

#ifdef __cplusplus
}
#endif

#endif
