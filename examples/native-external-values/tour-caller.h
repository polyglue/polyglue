#ifndef TOUR_CALLER_H
#define TOUR_CALLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Calls the guide service from C, where every value of the app crosses as its representation through the adapters. A failed check ends the program. */
void tour_caller_run(void);

#ifdef __cplusplus
}
#endif

#endif
