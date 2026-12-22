#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL edge line %d: %s errno=%d\n", __LINE__, #expr, errno); \
    exit(1); } } while (0)

static unsigned char src[4096], dst[4096];

static void expect_data(int fd, size_t n)
{
    CHECK(read(fd, dst, sizeof dst) == (ssize_t)n);
    CHECK(!memcmp(src, dst, n));
}

static void ready(int fd, short expected)
{
    struct pollfd p = { .fd = fd, .events = POLLIN | POLLOUT };
    CHECK(poll(&p, 1, 0) == 1 && p.revents == expected);
}

/* Fresh capacity=128. Move both cursors to 124, four bytes before wrap. */
static void wrap_fault(int fd)
{
    long page = sysconf(_SC_PAGESIZE);
    CHECK(page > 8);
    char *m = mmap(NULL, 2*page, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(m != MAP_FAILED && !mprotect(m+page, page, PROT_NONE));
    CHECK(write(fd, src, 124) == 124);
    expect_data(fd, 124);
    CHECK(write(fd, m+page-4, 8) == -1 && errno == EFAULT);
    CHECK(read(fd, dst, 1) == -1 && errno == EAGAIN);
    CHECK(write(fd, src, 8) == 8);
    CHECK(read(fd, m+page-4, 8) == -1 && errno == EFAULT);
    CHECK(!memcmp(m+page-4, src, 4));
    expect_data(fd, 8);
    CHECK(!munmap(m, 2*page));
    puts("PASS E09 second-span EFAULT preserves FIFO");
}

int main(int argc, char **argv)
{
    setbuf(stdout, NULL);
    int a = open("/dev/sbpipe0", O_RDWR | O_NONBLOCK);
    int b = open("/dev/sbpipe1", O_RDWR | O_NONBLOCK);
    CHECK(a >= 0 && b >= 0);
    for (size_t i = 0; i < sizeof src; i++)
        src[i] = (unsigned char)(i*37 + 11 + i/256);
    if (argc == 2) {
        int n = atoi(argv[1]);
        CHECK(n == 64 || n == 127 || n == 4096);
        for (int i = 0; i < 2; i++) {
            int fd = i ? b : a;
            CHECK(write(fd, src, n) == n);
            CHECK(write(fd, src, 1) == -1 && errno == EAGAIN);
            expect_data(fd, n);
        }
        printf("capacity=%d verified on both devices\n", n);
    } else {
        wrap_fault(a);
        CHECK(read(a, dst, 0) == 0);
        puts("PASS E01 zero read");
        CHECK(write(a, src, 63) == 63);
        expect_data(a, 63);
        puts("PASS E03 write 63");
        CHECK(write(a, src, 64) == 64);
        expect_data(a, 64);
        puts("PASS E04 write 64");
        ready(a, POLLOUT);
        puts("PASS E07 empty poll");
        CHECK(write(a, src, 65) == 65);
        ready(a, POLLIN | POLLOUT);
        CHECK(write(a, src+65, 64) == -1 && errno == EAGAIN);
        CHECK(write(a, src+65, 65) == 63);
        puts("PASS E05 64 vs 65 with 63 free");
        CHECK(write(a, src, 0) == 0);
        puts("PASS E02 zero write on full FIFO");
        CHECK(write(a, src, 1) == -1 && errno == EAGAIN);
        puts("PASS E06 full EAGAIN");
        ready(a, POLLIN);
        puts("PASS E08 full poll");
        ready(b, POLLOUT);
        CHECK(write(b, src, 64) == 64);
        expect_data(b, 64);
        expect_data(a, 128);
        ready(a, POLLOUT);
        puts("PASS E10 isolation and byte order");
    }
    CHECK(!close(a) && !close(b));
    return 0;
}
