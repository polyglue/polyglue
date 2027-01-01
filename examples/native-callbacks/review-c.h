#ifndef TRANSFERS_REVIEW_C_H
#define TRANSFERS_REVIEW_C_H

#ifdef __cplusplus
extern "C" {
#endif

// Uploads with a C callback that answers after it returned, and asks a C++ callback from C. Returns 0 when both behave as expected.
int transfers_review_c_caller(void);

#ifdef __cplusplus
}
#endif

#endif
