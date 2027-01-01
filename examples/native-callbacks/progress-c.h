#ifndef TRANSFERS_CHECK_C_H
#define TRANSFERS_CHECK_C_H

#ifdef __cplusplus
extern "C" {
#endif

// Attaches a C caller whose executor admits only the calling thread, gets the downloader service and binds a C progress callback. Returns 0 on success.
int transfers_check_c_caller_open(void);

// Runs the downloader with the C callbacks, on the caller thread and on a thread the service starts, and has it lend a receipt to a C callback. Returns 0 when all behave as expected.
int transfers_check_c_caller_run(void);

// Calls the downloader with an empty callback, which the service must reject. Returns 0 on rejection.
int transfers_check_c_caller_run_without_progress(void);

// Releases everything the C caller holds and closes its attachment. Returns 0 on success.
int transfers_check_c_caller_close(void);

#ifdef __cplusplus
}
#endif

#endif
