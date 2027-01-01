#ifndef CONFORMANCE_PAIRS_C_THREAD_H
#define CONFORMANCE_PAIRS_C_THREAD_H

#include <stdlib.h>

/* C11 threads are missing on Apple systems, so this host uses the threads of the platform. */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef DWORD c_thread_id;

static inline c_thread_id c_thread_current(void) {
    return GetCurrentThreadId();
}

static inline int c_thread_same(c_thread_id left, c_thread_id right) {
    return left == right;
}
#else
#include <pthread.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

typedef pthread_t c_thread_id;

static inline c_thread_id c_thread_current(void) {
    return pthread_self();
}

static inline int c_thread_same(c_thread_id left, c_thread_id right) {
    return pthread_equal(left, right);
}
#endif

/* A lock that needs no setup, for the state that the calls of several threads share. */
#ifdef _WIN32
typedef SRWLOCK c_lock;
#define C_LOCK_INIT SRWLOCK_INIT

static inline void c_lock_enter(c_lock* lock) {
    AcquireSRWLockExclusive(lock);
}

static inline void c_lock_leave(c_lock* lock) {
    ReleaseSRWLockExclusive(lock);
}

static inline void c_thread_pause(void) {
    Sleep(1);
}
#else
typedef pthread_mutex_t c_lock;
#define C_LOCK_INIT PTHREAD_MUTEX_INITIALIZER

static inline void c_lock_enter(c_lock* lock) {
    pthread_mutex_lock(lock);
}

static inline void c_lock_leave(c_lock* lock) {
    pthread_mutex_unlock(lock);
}

static inline void c_thread_pause(void) {
#ifdef __EMSCRIPTEN__
    /* The page has one thread, so a pause suspends this stack and lets the event loop work. */
    emscripten_sleep(1);
#else
    const struct timespec pause = {0, 1000000};
    nanosleep(&pause, NULL);
#endif
}
#endif

typedef struct c_thread_work {
    void (*run)(void* argument);
    void* argument;
} c_thread_work;

#ifdef _WIN32
static inline DWORD WINAPI c_thread_main(void* cookie) {
#else
static inline void* c_thread_main(void* cookie) {
#endif
    const c_thread_work work = *(const c_thread_work*)cookie;
    free(cookie);
    work.run(work.argument);
    return 0;
}

/* Runs the function on a new thread that nobody waits for. The answer is zero when no thread could start. */
static inline int c_thread_start(void (*run)(void* argument), void* argument) {
    c_thread_work* const work = (c_thread_work*)malloc(sizeof(*work));

    if (!work) {
        return 0;
    }

    work->run = run;
    work->argument = argument;
#ifdef _WIN32
    const HANDLE thread = CreateThread(NULL, 0, c_thread_main, work, 0, NULL);
    const int started = thread != NULL;
    started ? (void)CloseHandle(thread) : free(work);
#else
    pthread_t thread;
    const int started = pthread_create(&thread, NULL, c_thread_main, work) == 0;
    started ? (void)pthread_detach(thread) : free(work);
#endif
    return started;
}

#endif
