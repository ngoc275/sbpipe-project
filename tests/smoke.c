#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s (errno=%d)\n", __LINE__, #expr, errno); \
    return 1; } } while (0)

/* Fresh module, capacity=128. Nonblocking descriptors bound the test time. */
int main(void)
{
    unsigned char in[160], out[128];
    int a = open("/dev/sbpipe0", O_RDWR | O_NONBLOCK);
    int b = open("/dev/sbpipe1", O_RDWR | O_NONBLOCK);
    struct pollfd p = { .fd = a, .events = POLLIN | POLLOUT };

    CHECK(a >= 0 && b >= 0);
    for (size_t i = 0; i < sizeof in; ++i)
        in[i] = (unsigned char)i;
    CHECK(lseek(a, 0, SEEK_SET) == -1 && errno == ESPIPE);
    CHECK(read(a, out, 1) == -1 && errno == EAGAIN);
    CHECK(write(a, in, 100) == 100);
    CHECK(write(b, "xyz", 3) == 3);
    CHECK(write(a, in, 64) == -1 && errno == EAGAIN);
    CHECK(read(a, out, 80) == 80 && memcmp(out, in, 80) == 0);
    CHECK(write(a, in + 100, 60) == 60);
    CHECK(read(a, out, 128) == 80 && memcmp(out, in + 80, 80) == 0);
    CHECK(read(b, out, 10) == 3 && memcmp(out, "xyz", 3) == 0);
    CHECK(write(a, in, 160) == 128);
    CHECK(poll(&p, 1, 0) == 1 && (p.revents & POLLIN) && !(p.revents & POLLOUT));
    CHECK(read(a, out, 128) == 128 && memcmp(out, in, 128) == 0);
    CHECK(close(a) == 0 && close(b) == 0);
    a = open("/dev/sbpipe0", O_RDONLY | O_NONBLOCK);
    CHECK(a >= 0 && read(a, out, 1) == 0);
    close(a);
    puts("PASS: stream, FIFO, wrap, isolation, EAGAIN, partial write, poll, EOF");
    return 0;
}
