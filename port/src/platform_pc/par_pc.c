/*
 * par_pc.c - tiny fork/join worker pool for the software renderers.
 *
 * pc_par_run(fn, ctx) runs fn(ctx) on every thread of the pool (the caller
 * included) and returns when all are done. fn balances the work itself by
 * claiming chunks with pc_par_next(). PHG_THREADS=N sets the pool size
 * (default: CPU count, at most 4; 1 = everything on the calling thread).
 */
#include "platform_pc.h"

#include <stdlib.h>

#include <SDL.h>

#define PC_PAR_MAX 4

static int         s_threads = -1;
static SDL_Thread *s_thr[PC_PAR_MAX];
static SDL_sem    *s_start[PC_PAR_MAX];
static SDL_sem    *s_done;
static void      (*s_fn)(void *);
static void       *s_ctx;
static volatile int s_quit;

static int worker(void *arg) {
    int id = (int)(intptr_t)arg;
    for (;;) {
        SDL_SemWait(s_start[id]);
        if (s_quit) {
            return 0;
        }
        s_fn(s_ctx);
        SDL_SemPost(s_done);
    }
}

int pc_par_threads(void) {
    if (s_threads >= 0) {
        return s_threads;
    }
    int n = SDL_GetCPUCount();
    const char *e = getenv("PHG_THREADS");
    if (e != NULL && e[0] != '\0') {
        n = atoi(e);
    }
    if (n > PC_PAR_MAX) n = PC_PAR_MAX;
    if (n < 1) n = 1;
    s_threads = 1;
    if (n > 1) {
        s_done = SDL_CreateSemaphore(0);
        for (int i = 1; i < n && s_done != NULL; i++) {
            s_start[i] = SDL_CreateSemaphore(0);
            s_thr[i] = s_start[i] != NULL ? SDL_CreateThread(worker, "phg-par", (void *)(intptr_t)i) : NULL;
            if (s_thr[i] == NULL) {
                break;
            }
            s_threads = i + 1;
        }
    }
    pc_log("par: %d render thread(s)", s_threads);
    return s_threads;
}

void pc_par_run(void (*fn)(void *), void *ctx) {
    int n = pc_par_threads();
    if (n <= 1) {
        fn(ctx);
        return;
    }
    s_fn = fn;
    s_ctx = ctx;
    for (int i = 1; i < n; i++) {
        SDL_SemPost(s_start[i]);
    }
    fn(ctx);
    for (int i = 1; i < n; i++) {
        SDL_SemWait(s_done);
    }
}

/* Split form: pc_par_begin starts fn on the worker threads only and returns; the caller does other work,
 * then pc_par_end runs fn on the calling thread too (it picks up the chunks left) and waits for the workers. */
void pc_par_begin(void (*fn)(void *), void *ctx) {
    int n = pc_par_threads();
    s_fn = fn;
    s_ctx = ctx;
    for (int i = 1; i < n; i++) {
        SDL_SemPost(s_start[i]);
    }
}

void pc_par_end(void) {
    int n = pc_par_threads();
    s_fn(s_ctx);
    for (int i = 1; i < n; i++) {
        SDL_SemWait(s_done);
    }
}

/* Claims the next chunk index (0, 1, 2...) of a pc_par_run() job. */
int pc_par_next(PcParCtr *ctr) {
    return SDL_AtomicAdd((SDL_atomic_t *)ctr, 1);
}
