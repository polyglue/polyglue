#ifndef LISTS_HANDOVER_H
#define LISTS_HANDOVER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the C store, which this file keeps until release_c_list_store. */
void create_c_list_handover(void);

/* Calls the C store and the store in the service slot from C. */
void check_c_list_callers(void);

/* Puts the C store in the service slot. */
void set_c_list_store_service(void);

/* Releases the C store and the slot reference this file holds. */
void release_c_list_store(void);

#ifdef __cplusplus
}
#endif

#endif
