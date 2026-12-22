#ifndef CONFORMANCE_PAIRS_C_THREAD_H
#define CONFORMANCE_PAIRS_C_THREAD_H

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
    const struct timespec pause = {0, 1000000};
    nanosleep(&pause, NULL);
}
#endif

typedef struct c_thread_work {
    void (*run)(void* argument);
    void* argument;
} c_thread_work;

#ifdef _WIN32
static inline DWORD WINAPI c_thread_main(void* cookie) {
    const c_thread_work* const work = (const c_thread_work*)cookie;
    work->run(work->argument);
    return 0;
}

/* Runs the function on a new thread and waits for its end. The answer is zero when no thread could start. */
static inline int c_thread_run(void (*run)(void* argument), void* argument) {
    c_thread_work work = {run, argument};
    const HANDLE thread = CreateThread(NULL, 0, c_thread_main, &work, 0, NULL);

    if (!thread) {
        return 0;
    }

    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    return 1;
}
#else
static inline void* c_thread_main(void* cookie) {
    const c_thread_work* const work = (const c_thread_work*)cookie;
    work->run(work->argument);
    return NULL;
}

/* Runs the function on a new thread and waits for its end. The answer is zero when no thread could start. */
static inline int c_thread_run(void (*run)(void* argument), void* argument) {
    c_thread_work work = {run, argument};
    pthread_t thread;
    return pthread_create(&thread, NULL, c_thread_main, &work) == 0 && pthread_join(thread, NULL) == 0;
}
#endif

#endif
