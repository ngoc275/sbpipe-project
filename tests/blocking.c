#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s errno=%d\n",__LINE__,#x,errno); _Exit(1); } } while (0)
enum op { READ1, WRITE64, WAIT_READ, WAIT_WRITE };
static int rd, wr, err;
static enum op action;
static pthread_t thread;
static atomic_int tid, done;
static ssize_t result;
static char value, block[64];
static void handler(int signo) { (void)signo; }
static void *worker(void *unused)
{
    (void)unused;
    struct pollfd p = { .fd = action == WAIT_READ ? rd : wr,
                        .events = action == WAIT_READ ? POLLIN : POLLOUT };
    atomic_store(&tid, gettid());
    if (action == READ1) result = read(rd, &value, 1);
    else if (action == WRITE64) result = write(wr, block, 64);
    else {
        result = poll(&p, 1, 5000);
        if (result == 1 && !(p.revents & p.events)) result = -2;
    }
    err = errno;
    atomic_store(&done, 1);
    return NULL;
}
/* Confirm sleep in the guest instead of relying on a fixed start delay. */
static void sleeping(void)
{
    for (int i = 0; i < 300; i++) {
        CHECK(!atomic_load(&done));
        int t = atomic_load(&tid);
        if (t) {
            char path[80], line[512];
            snprintf(path, sizeof path, "/proc/self/task/%d/stat", t);
            FILE *f = fopen(path, "r");
            CHECK(f && fgets(line, sizeof line, f));
            fclose(f);
            char *end = strrchr(line, ')');
            if (end && end[2] == 'S') {
                usleep(30000);
                CHECK(!atomic_load(&done));
                return;
            }
        }
        usleep(10000);
    }
    CHECK(0 && "worker did not sleep");
}
static void begin(enum op op)
{
    action = op;
    atomic_store(&done, 0);
    atomic_store(&tid, 0);
    CHECK(!pthread_create(&thread, NULL, worker, NULL));
    sleeping();
}
static void finish(ssize_t expected)
{
    CHECK(!pthread_join(thread, NULL));
    if (result != expected)
        fprintf(stderr, "I/O result=%zd expected=%zd worker_errno=%d (%s)\n",
                result, expected, err, err ? strerror(err) : "none");
    CHECK(result == expected);
    if (expected == -1) CHECK(err == EINTR);
}
int main(void)
{
    const char *path = "/dev/sbpipe0";
    char in[128], out[128];
    struct sigaction sa = { .sa_handler = handler };
    sigemptyset(&sa.sa_mask);
    CHECK(!sigaction(SIGUSR1, &sa, NULL));
    memset(in, 'x', sizeof in);
    memset(block, 'B', sizeof block);
    setbuf(stdout, NULL);
    rd = open(path, O_RDONLY);
    wr = open(path, O_WRONLY);
    CHECK(rd >= 0 && wr >= 0);
    puts("RUN B01 read wakes on write");
    begin(READ1);
    CHECK(write(wr, "A", 1) == 1);
    finish(1);
    CHECK(value == 'A');
    puts("PASS B01 read wakes on write");
    begin(READ1);
    CHECK(!pthread_kill(thread, SIGUSR1));
    finish(-1);
    puts("PASS B02 interrupted read");
    begin(WAIT_READ);
    CHECK(write(wr, "P", 1) == 1);
    finish(1);
    CHECK(read(rd, out, 1) == 1 && out[0] == 'P');
    puts("PASS B03 poll wakes for data");
    CHECK(write(wr, in, 128) == 128);
    begin(WRITE64);
    CHECK(!pthread_kill(thread, SIGUSR1));
    finish(-1);
    puts("PASS B04 interrupted write");
    begin(WRITE64);
    CHECK(read(rd, out, 63) == 63 && !memcmp(out, in, 63));
    sleeping();
    CHECK(read(rd, out, 1) == 1 && out[0] == 'x');
    finish(64);
    puts("PASS B05 writer waits until all 64 bytes fit");
    begin(WAIT_WRITE);
    CHECK(read(rd, out, 1) == 1 && out[0] == 'x');
    finish(1);
    CHECK(read(rd, out, 128) == 127);
    CHECK(!memcmp(out, in, 63) && !memcmp(out+63, block, 64));
    puts("PASS B06 poll wakes for space and FIFO preserved");
    long page = sysconf(_SC_PAGESIZE);
    CHECK(page > 64);
    char *mem = mmap(NULL, 2*page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(mem != MAP_FAILED && !mprotect(mem+page, page, PROT_NONE));
    CHECK(write(wr, "abcdef", 6) == 6);
    CHECK(write(wr, mem+page-4, 8) == -1 && errno == EFAULT);
    CHECK(read(rd, mem+page-3, 6) == -1 && errno == EFAULT);
    CHECK(read(rd, out, sizeof out) == 6 && !memcmp(out, "abcdef", 6));
    CHECK(!munmap(mem, 2*page));
    puts("PASS B07 EFAULT preserves FIFO on read and write");
    int second = open(path, O_WRONLY);
    CHECK(second >= 0);
    begin(READ1);
    CHECK(!close(second));
    sleeping();
    CHECK(!close(wr));
    finish(0);
    close(rd);
    puts("PASS B08 EOF only after last writer closes");
    return 0;
}
