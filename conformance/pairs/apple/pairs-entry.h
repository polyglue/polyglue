#ifndef CONFORMANCE_PAIRS_PAIRS_ENTRY_H
#define CONFORMANCE_PAIRS_PAIRS_ENTRY_H

#ifdef __cplusplus
extern "C" {
#endif

// Runs every ordered pair inside the app binary, writes the passed cases to the named file and returns zero, or prints a failure and returns one.
int pairs_run(const char* output);

#ifdef __cplusplus
}
#endif

#endif
