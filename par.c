/* Small persistent thread pool implementing par_for() from sim.h. */
#include <pthread.h>
#include <stdlib.h>
#include "sim.h"

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t go = PTHREAD_COND_INITIALIZER, done = PTHREAD_COND_INITIALIZER;
static JobFn job; static int job_n, job_next, job_active, job_gen, quitting, nworkers;
static pthread_t th[8];

static void run_jobs(void) {            /* mutex held on entry and exit */
    while (job_next < job_n) {
        int i = job_next++;
        pthread_mutex_unlock(&mu);
        job(i);
        pthread_mutex_lock(&mu);
    }
}
static void *worker(void *arg) {
    (void)arg;
    int seen = 0;
    pthread_mutex_lock(&mu);
    for (;;) {
        while (!quitting && seen == job_gen) pthread_cond_wait(&go, &mu);
        if (quitting) break;
        seen = job_gen;
        job_active++;
        run_jobs();
        if (--job_active == 0) pthread_cond_signal(&done);
    }
    pthread_mutex_unlock(&mu);
    return 0;
}

void par_init(int threads) {            /* threads = total including the caller */
    nworkers = threads - 1 > 7 ? 7 : threads - 1;
    for (int i = 0; i < nworkers; i++)
        if (pthread_create(&th[i], 0, worker, 0)) { nworkers = i; break; }
}
void par_shutdown(void) {
    pthread_mutex_lock(&mu); quitting = 1; pthread_cond_broadcast(&go); pthread_mutex_unlock(&mu);
    for (int i = 0; i < nworkers; i++) pthread_join(th[i], 0);
    nworkers = 0;
}
void par_for(JobFn fn, int n) {
    if (nworkers == 0) { for (int i = 0; i < n; i++) fn(i); return; }
    pthread_mutex_lock(&mu);
    job = fn; job_n = n; job_next = 0; job_gen++;
    pthread_cond_broadcast(&go);
    job_active++;                       /* the caller works too */
    run_jobs();
    job_active--;
    /* job_next >= job_n here; wait for workers still inside a job */
    while (job_active > 0) pthread_cond_wait(&done, &mu);
    pthread_mutex_unlock(&mu);
}
