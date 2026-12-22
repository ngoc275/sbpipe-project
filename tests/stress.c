#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { N = 4, SECONDS = 60 };
struct record {
    uint32_t magic, writer;
    uint64_t seq;
    unsigned char data[48];
};
_Static_assert(sizeof(struct record) == 64, "record size");
struct worker { int fd; unsigned id; uint64_t total; };
struct bitmap { unsigned char *bits; size_t bytes; };
static struct bitmap seen[N];
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static pthread_barrier_t gate;
static double start;
static void fail(const char *msg)
{
    fprintf(stderr, "FAIL stress: %s (errno=%d)\n", msg, errno);
    _Exit(1);
}
static double now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) fail("clock");
    return ts.tv_sec + ts.tv_nsec / 1e9;
}
static struct record make_record(unsigned id, uint64_t seq)
{
    struct record r = { .magic = 0x53425031, .writer = id, .seq = seq };
    uint64_t x = (seq + 1) * 2654435761ULL + id;
    for (size_t i = 0; i < sizeof r.data; i++) {
        x = x * 6364136223846793005ULL + 1;
        r.data[i] = x >> 56;
    }
    return r;
}
static void verify(const struct record *r)
{
    if (r->writer >= N || r->seq >= (1ULL << 30)) fail("invalid ID");
    struct record want = make_record(r->writer, r->seq);
    if (memcmp(&want, r, sizeof want)) fail("mixed or corrupt record");
    size_t byte = r->seq / 8;
    unsigned mask = 1U << (r->seq % 8);
    /* Protect accounting only. No lock around read() or write(). */
    pthread_mutex_lock(&guard);
    struct bitmap *m = &seen[r->writer];
    if (byte >= m->bytes) {
        size_t size = (byte / 4096 + 1) * 4096;
        unsigned char *tmp = realloc(m->bits, size);
        if (!tmp) fail("bitmap allocation");
        memset(tmp + m->bytes, 0, size - m->bytes);
        m->bits = tmp;
        m->bytes = size;
    }
    if (m->bits[byte] & mask) fail("duplicate record");
    m->bits[byte] |= mask;
    pthread_mutex_unlock(&guard);
}
static void *writer(void *arg)
{
    struct worker *w = arg;
    pthread_barrier_wait(&gate);
    while (now() - start < SECONDS) {
        struct record r = make_record(w->id, w->total);
        if (write(w->fd, &r, sizeof r) != sizeof r) fail("short or failed write");
        w->total++;
    }
    if (close(w->fd)) fail("writer close");
    return NULL;
}
static void *reader(void *arg)
{
    struct worker *w = arg;
    pthread_barrier_wait(&gate);
    for (;;) {
        struct record r;
        ssize_t n = read(w->fd, &r, sizeof r);
        if (!n) break;
        if (n != sizeof r) fail("short or failed read");
        verify(&r);
        w->total++;
    }
    close(w->fd);
    return NULL;
}
int main(void)
{
    pthread_t threads[2*N];
    struct worker jobs[2*N] = {0};
    uint64_t tx = 0, rx = 0;
#ifdef PIPE_SELFTEST
    int fd[2];
    if (pipe(fd)) fail("pipe");
#endif
    if (pthread_barrier_init(&gate, NULL, 2*N+1)) fail("barrier");
    for (unsigned i = 0; i < 2*N; ++i) {
        jobs[i].id = i;
#ifdef PIPE_SELFTEST
        jobs[i].fd = dup(fd[i < N]);
#else
        jobs[i].fd = open("/dev/sbpipe0", i < N ? O_WRONLY : O_RDONLY);
#endif
        if (jobs[i].fd < 0) fail("open");
        if (pthread_create(&threads[i], NULL, i < N ? writer : reader, &jobs[i]))
            fail("pthread_create");
    }
#ifdef PIPE_SELFTEST
    close(fd[0]);
    close(fd[1]);
#endif
    puts("Starting 4 writers + 4 readers, 64-byte records, 60 s");
    fflush(stdout);
    start = now();
    pthread_barrier_wait(&gate);
    for (unsigned i = 0; i < 2*N; i++)
        if (pthread_join(threads[i], NULL)) fail("join");
    for (unsigned i = 0; i < N; i++) {
        uint64_t n = jobs[i].total;
        printf("W%u=%lu R%u=%lu\n", i, (unsigned long)n, i, (unsigned long)jobs[i+N].total);
        if (!n || !jobs[i+N].total) fail("inactive worker");
        tx += n;
        rx += jobs[i+N].total;
        for (uint64_t j = 0; j < n; j++)
            if (j/8 >= seen[i].bytes || !(seen[i].bits[j/8] & (1U << (j%8))))
                fail("missing record");
        free(seen[i].bits);
    }
    if (tx != rx) fail("total mismatch");
    printf("PASS stress: elapsed=%.3fs written=%lu read=%lu bytes=%lu missing=0 duplicate=0 corrupt=0\n",
           now()-start, (unsigned long)tx, (unsigned long)rx, (unsigned long)(tx*64));
    return 0;
}
