/* tvxi11.c - test libvxi11 against the fake instrument in fakedev.c */

/* Run with: fakedev ./tvxi11
 */

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/resource.h>
#if HAVE_STDBOOL_H
#include <stdbool.h>
#else
typedef enum { false=0, true=1 } bool;
#endif

#include "vxi11_device.h"
#include "vxi11.h"

/* The "slow" device takes 600ms per 4 byte chunk, so one chunk fits in this
 * timeout but two do not.
 */
#define SLOW_TIMEOUT_MS     1000

static int test_count;
static int fail_count;

static void
ok(bool pass, const char *desc)
{
    printf("%s %d - %s\n", pass ? "ok" : "not ok", ++test_count, desc);
    if (!pass)
        fail_count++;
    fflush(stdout);
}

/* Like ok(), but show the vxi11 error code if it is not the expected one.
 */
static void
ok_err(vxi11dev_t v, int err, int expected, const char *desc)
{
    ok(err == expected, desc);
    if (err != expected)
        printf("# expected error %d, got %d (%s)\n", expected, err,
               vxi11_strerror(v, err));
}

static vxi11dev_t
xopen(const char *device)
{
    char name[128];
    vxi11dev_t v;
    int err;

    if (!(v = vxi11_create())) {
        printf("Bail out! out of memory\n");
        exit(1);
    }
    snprintf(name, sizeof(name), "127.0.0.1:%s", device);
    if ((err = vxi11_open(v, name, false)) != 0) {
        printf("Bail out! %s: %s\n", name, vxi11_strerror(v, err));
        exit(1);
    }
    return v;
}

static void
xclose(vxi11dev_t v)
{
    vxi11_close(v);
    vxi11_destroy(v);
}

static void
test_open(void)
{
    vxi11dev_t v;
    char buf[80];

    v = xopen("inst0");
    ok_err(v, vxi11_writestr(v, "*IDN?"), 0, "inst0: write works");
    ok_err(v, vxi11_readstr(v, buf, sizeof(buf)), 0, "inst0: read works");
    ok(!strncmp(buf, "gpib-utils,fakedev,", 19), "inst0: got idn string");
    xclose(v);

    v = vxi11_create();
    ok_err(v, vxi11_open(v, "127.0.0.1:nosuchdev", false), VXI11_ERR_NODEVICE,
           "open of unknown device fails");
    vxi11_destroy(v);
}

/* Write a message, read it back, and compare.
 */
static void
test_echo(const char *device, char *msg)
{
    vxi11dev_t v = xopen(device);
    char desc[128];
    char buf[256];
    int n = 0;

    snprintf(desc, sizeof(desc), "%s: write works", device);
    ok_err(v, vxi11_writestr(v, msg), 0, desc);
    snprintf(desc, sizeof(desc), "%s: read works", device);
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), 0, desc);
    snprintf(desc, sizeof(desc), "%s: message is intact", device);
    ok(n == strlen(msg) && !memcmp(buf, msg, n), desc);
    xclose(v);
}

/* A device that returns more than was asked for must not overflow the buffer.
 */
static void
test_oversize(void)
{
    vxi11dev_t v = xopen("oversize");
    char buf[64];
    int n = -1;
    int i;

    memset(buf, '.', sizeof(buf));
    vxi11_writestr(v, "0123456789012345678901234567890123456789");
    ok_err(v, vxi11_read(v, buf, 16, &n), VXI11_ERR_IOERROR,
           "oversize: read fails");
    ok(n == 0, "oversize: number of bytes read is zero");
    for (i = 16; i < sizeof(buf); i++)
        if (buf[i] != '.')
            break;
    ok(i == sizeof(buf), "oversize: buffer did not overflow");
    xclose(v);
}

static void
test_read_error(void)
{
    vxi11dev_t v = xopen("readerr");
    char buf[16];
    int n;

    vxi11_writestr(v, "foo");
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), VXI11_ERR_ABORT,
           "readerr: error from device is returned");
    xclose(v);
}

static void
test_timeout(void)
{
    vxi11dev_t v;
    char buf[64];
    int n;

    v = xopen("slow");
    vxi11_set_iotimeout(v, SLOW_TIMEOUT_MS);
    ok_err(v, vxi11_writestr(v, "0123456789ab"), VXI11_ERR_IOTIMEOUT,
           "slow: write times out");
    xclose(v);

    v = xopen("slow");
    vxi11_writestr(v, "0123456789ab");
    vxi11_set_iotimeout(v, SLOW_TIMEOUT_MS);
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), VXI11_ERR_IOTIMEOUT,
           "slow: read times out");
    xclose(v);

    /* The timeout is exceeded, but only once all data has been received. */
    v = xopen("slow");
    vxi11_writestr(v, "01234567");
    vxi11_set_iotimeout(v, SLOW_TIMEOUT_MS);
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), 0,
           "slow: late but complete read works");
    ok(n == 8 && !memcmp(buf, "01234567", 8), "slow: message is intact");
    xclose(v);
}

/* The device waits for the I/O timeout to expire before it reports the error,
 * so the RPC must not time out first.
 */
static void
test_silent(void)
{
    vxi11dev_t v = xopen("silent");
    char buf[64];
    int n;

    vxi11_set_iotimeout(v, 500);
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), VXI11_ERR_IOTIMEOUT,
           "silent: I/O timeout is reported by the device");
    ok_err(v, vxi11_writestr(v, "foo"), 0,
           "silent: device is usable after timeout");
    xclose(v);
}

static void
test_termchar(void)
{
    vxi11dev_t v = xopen("inst0");
    char buf[64];

    vxi11_set_termchar(v, ';');
    vxi11_set_termcharset(v, true);
    vxi11_writestr(v, "foo;bar");
    vxi11_readstr(v, buf, sizeof(buf));
    ok(!strcmp(buf, "foo;"), "termchar: read stops at termchar");
    vxi11_readstr(v, buf, sizeof(buf));
    ok(!strcmp(buf, "bar"), "termchar: next read returns the rest");
    xclose(v);
}

static void
test_generic(void)
{
    vxi11dev_t v = xopen("inst0");
    unsigned char stb = 0;
    char buf[64];
    int n;

    ok_err(v, vxi11_readstb(v, &stb), 0, "readstb works");
    ok(stb == 0x42, "readstb returned the status byte");
    ok_err(v, vxi11_trigger(v), 0, "trigger works");
    ok_err(v, vxi11_remote(v), 0, "remote works");
    ok_err(v, vxi11_local(v), 0, "local works");
    vxi11_writestr(v, "foo");
    ok_err(v, vxi11_clear(v), 0, "clear works");
    ok_err(v, vxi11_read(v, buf, sizeof(buf), &n), VXI11_ERR_IOTIMEOUT,
           "clear discarded pending data");
    xclose(v);
}

static void
test_lock(void)
{
    vxi11dev_t v1 = xopen("inst0");
    vxi11dev_t v2 = xopen("inst0");

    ok_err(v1, vxi11_unlock(v1), VXI11_ERR_NOLOCK,
           "unlock fails if not locked");
    ok_err(v1, vxi11_lock(v1), 0, "lock works");
    ok_err(v1, vxi11_writestr(v1, "foo"), 0, "write works with lock held");
    ok_err(v2, vxi11_writestr(v2, "foo"), VXI11_ERR_LOCKED,
           "write fails if locked by another link");
    ok_err(v1, vxi11_unlock(v1), 0, "unlock works");
    vxi11_set_lockpolicy(v2, true, 1000);
    ok_err(v2, vxi11_writestr(v2, "foo"), 0, "write works with doLocking");
    ok_err(v1, vxi11_writestr(v1, "foo"), 0, "doLocking released the lock");
    xclose(v2);
    xclose(v1);
}

/* Read 100MB in total.  Memory use should not grow by anything like that.
 */
static void
test_leak(void)
{
    const int size = 500*1024;
    const int count = 200;
    vxi11dev_t v = xopen("big");
    struct rusage before, after;
    char *buf = malloc(size);
    int i, n, err = 0;

    memset(buf, 'x', size);
    for (i = 0; i < count && err == 0; i++) {
        if (i == 10) /* let memory use settle first */
            getrusage(RUSAGE_SELF, &before);
        if ((err = vxi11_write(v, buf, size)) == 0)
            err = vxi11_read(v, buf, size, &n);
    }
    getrusage(RUSAGE_SELF, &after);
    ok_err(v, err, 0, "big: repeated large reads work");
    ok(i == count && after.ru_maxrss - before.ru_maxrss < 20*1024,
       "big: read does not leak memory");
    free(buf);
    xclose(v);
}

/* Return the size of debug output written to stderr by one write.
 */
static long
debug_output_size(bool enable)
{
    vxi11dev_t v = xopen("inst0");
    FILE *f = tmpfile();
    int saved = dup(STDERR_FILENO);
    long size = -1;

    if (f && saved >= 0) {
        fflush(stderr);
        dup2(fileno(f), STDERR_FILENO);
        vxi11_set_device_debug(enable);
        vxi11_writestr(v, "foo");
        fflush(stderr);
        dup2(saved, STDERR_FILENO);
        size = lseek(fileno(f), 0, SEEK_END);
        fclose(f);
        close(saved);
    }
    vxi11_set_device_debug(false);
    xclose(v);
    return size;
}

static void
test_debug(void)
{
    ok(debug_output_size(true) > 0, "debug output can be turned on");
    ok(debug_output_size(false) == 0, "debug output can be turned off");
}

int
main(int argc, char *argv[])
{
    test_open();
    test_echo("inst0", "hello world");
    test_echo("small", "abcdefghijklmnopqrstuvwxyz");
    test_echo("zerosize", "abcdefghijklmnopqrstuvwxyz");
    test_oversize();
    test_read_error();
    test_timeout();
    test_silent();
    test_termchar();
    test_generic();
    test_lock();
    test_leak();
    test_debug();

    printf("1..%d\n", test_count);
    if (fail_count > 0)
        printf("# %d of %d tests failed\n", fail_count, test_count);
    return fail_count > 0 ? 1 : 0;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
