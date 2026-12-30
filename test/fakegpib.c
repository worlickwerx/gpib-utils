/* fakegpib.c - fake linux-gpib library that talks to fakedev */

/* Load this with LD_PRELOAD to run a program that was built with linux-gpib
 * when there is no GPIB hardware.  Only the functions used by libinst are
 * replaced.
 *
 * Board 0 is the only one present.  The instrument at primary address PAD and
 * secondary address SAD is fakedev's "gpib0,PAD" or "gpib0,PAD,SAD" device,
 * which is how a VXI-11/GPIB gateway would name it.
 *
 * Error handling was modeled on linux-gpib 4.3.7.  Not implemented: automatic
 * serial polling, so ibsta never contains RQS.
 */

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <gpib/ib.h>
#include <rpc/rpc.h>

#include "vxi11.h"
#include "vxi11_core.h"

#define MAXDEV      16
#define SAD_OFFSET  0x60

struct dev {
    bool inuse;
    CLIENT *core;           /* NULL if there is no instrument at address */
    long lid;
    unsigned long timeout;  /* msec */
    int eos;                /* end of string character */
    bool reos;              /* end reads on eos */
    bool eot;               /* assert EOI with last byte written */
};

static struct dev devs[MAXDEV];

volatile int ibsta, ibcnt, iberr;

/* Indexed by enum gpib_timeout.  Round up to one msec.
 * There is no way to ask VXI-11 for an infinite timeout.
 */
static const unsigned long timeouts[] = {
    1000000, 1, 1, 1, 1, 1, 3, 10, 30, 100, 300, 1000, 3000, 10000, 30000,
    100000, 300000, 1000000,
};

static int
success(int status)
{
    ibsta = CMPL | status;
    return ibsta;
}

static int
failure(int error, int status)
{
    iberr = error;
    ibsta = CMPL | ERR | status;
    return ibsta;
}

/* Set status from a VXI-11 result. */
static int
result(int err)
{
    if (err == VXI11_ERR_SUCCESS)
        return success(0);
    if (err == VXI11_ERR_IOTIMEOUT)
        return failure(EABO, TIMO);
    return failure(EDVR, 0);
}

static struct dev *
lookup(int ud)
{
    if (ud < 0 || ud >= MAXDEV || !devs[ud].inuse)
        return NULL;
    return &devs[ud];
}

int
ibdev(int board, int pad, int sad, int timo, int eot, int eosmode)
{
    struct dev *d;
    unsigned short abort_port;
    unsigned long max_recv;
    char name[32];
    int ud;

    if (pad < 0 || pad > gpib_addr_max
            || (sad != 0 && (sad < SAD_OFFSET
                             || sad > SAD_OFFSET + gpib_sad_max))
            || timo < TNONE || timo > T1000s) {
        failure(EARG, 0);
        return -1;
    }
    if (board != 0) {
        failure(EDVR, 0);
        return -1;
    }
    for (ud = 0; ud < MAXDEV; ud++)
        if (!devs[ud].inuse)
            break;
    if (ud == MAXDEV) {
        failure(ETAB, 0);
        return -1;
    }
    d = &devs[ud];
    d->inuse = true;
    d->timeout = timeouts[timo];
    d->eot = eot;
    d->eos = eosmode & 0xff;
    d->reos = (eosmode & REOS);

    if (sad == 0)
        snprintf(name, sizeof(name), "gpib0,%d", pad);
    else
        snprintf(name, sizeof(name), "gpib0,%d,%d", pad, sad - SAD_OFFSET);
    if (vxi11_open_core_channel("127.0.0.1", &d->core) != 0) {
        fprintf(stderr, "fakegpib: fakedev is not running\n");
        exit(1);
    }
    /* It is not an error to open an address with no instrument. */
    if (vxi11_create_link(d->core, 0, false, 0, name, &d->lid,
                          &abort_port, &max_recv) != 0) {
        vxi11_close_core_channel(d->core);
        d->core = NULL;
    }
    success(0);
    return ud;
}

int
ibonl(int ud, int onl)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (!onl) {
        if (d->core) {
            (void)vxi11_destroy_link(d->core, d->lid);
            vxi11_close_core_channel(d->core);
            d->core = NULL;
        }
        d->inuse = false;
    }
    return success(0);
}

int
ibrd(int ud, void *buf, long count)
{
    struct dev *d = lookup(ud);
    long flags;
    int reason = 0;
    int n, err;

    ibcnt = 0;
    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return failure(EABO, TIMO);
    flags = d->reos ? VXI11_FLAG_TERMCHRSET : 0;
    while (ibcnt < count && !(reason & (VXI11_REASON_CHR | VXI11_REASON_END))) {
        err = vxi11_device_read(d->core, d->lid, flags, d->timeout, 0, d->eos,
                                &reason, (char *)buf + ibcnt, &n,
                                count - ibcnt);
        if (err)
            return result(err);
        ibcnt += n;
    }
    if (reason & (VXI11_REASON_CHR | VXI11_REASON_END))
        return success(END);
    return success(0);
}

int
ibwrt(int ud, const void *buf, long count)
{
    struct dev *d = lookup(ud);
    unsigned long size;
    int err;

    ibcnt = 0;
    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return failure(ENOL, 0);
    err = vxi11_device_write(d->core, d->lid, d->eot ? VXI11_FLAG_ENDW : 0,
                             d->timeout, 0, (char *)buf, count, &size);
    if (err)
        return result(err);
    ibcnt = size;
    return success(d->eot ? END : 0);
}

int
ibrsp(int ud, char *status)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return failure(EABO, TIMO);
    return result(vxi11_device_readstb(d->core, d->lid, 0, d->timeout, 0,
                                       (unsigned char *)status));
}

/* Without a listener, the following still appear to work since commands are
 * acknowledged by any device on the bus.
 */

int
ibclr(int ud)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return success(0);
    return result(vxi11_device_clear(d->core, d->lid, 0, d->timeout, 0));
}

int
ibtrg(int ud)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return success(0);
    return result(vxi11_device_trigger(d->core, d->lid, 0, d->timeout, 0));
}

int
ibloc(int ud)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (!d->core)
        return success(0);
    return result(vxi11_device_local(d->core, d->lid, 0, d->timeout, 0));
}

int
ibtmo(int ud, int timo)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    if (timo < TNONE || timo > T1000s)
        return failure(EARG, 0);
    d->timeout = timeouts[timo];
    return success(0);
}

int
ibconfig(int ud, int option, int value)
{
    struct dev *d = lookup(ud);

    if (!d)
        return failure(EDVR, 0);
    switch (option) {
        case IbcEOT:
            d->eot = value;
            break;
        case IbcEOSrd:
            d->reos = value;
            break;
        case IbcEOSchar:
            if ((value & 0xff) != value)
                return failure(EARG, 0);
            d->eos = value;
            break;
        default:
            return failure(EARG, 0);
    }
    return success(0);
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
