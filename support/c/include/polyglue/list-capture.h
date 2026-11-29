#ifndef POLYGLUE_LIST_CAPTURE_H
#define POLYGLUE_LIST_CAPTURE_H

#include <polyglue/list.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status PG_CALL pg_list_measure(pg_list_kind kind, pg_list_view view, uint64_t* total);
pg_list_view PG_CALL pg_list_capture(pg_list_view view, uint8_t** cursor);

#ifdef __cplusplus
}
#endif

#endif
