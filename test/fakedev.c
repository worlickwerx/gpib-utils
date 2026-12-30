/* fakedev.c - run a command with a fake VXI-11 instrument available */

/* Usage: fakedev command [args...]
 *
 * Start a VXI-11 core channel server on the loopback interface, run command,
 * then clean up and exit with the command's exit code.  The server must
 * register with rpcbind since that is how VXI-11 clients find it.  Exit with
 * 77 (automake's code for a skipped test) if rpcbind is not running, or if
 * another VXI-11 server is already registered.
 *
 * The behavior of the instrument is selected by the device name that the
 * client opens, e.g. "127.0.0.1:inst0".  See devtab[] below.
 *
 * Most devices send back the last message received, except that "*IDN?" is
 * answered with an identification string.  The ics8064 and hp3488 devices
 * implement the commands used by ics8064(1) and hp3488(1).
 *
 * An ICS 8065 configuration service is also provided.  See fakeconfig.c.
 *
 * Not implemented: abort channel, interrupt channel, docmd, lock timeouts.
 */

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <rpc/rpc.h>
#include <rpc/pmap_clnt.h>

#include "vxi11.h"
#include "ics8000.h"

#define EXIT_SKIP   77
#define MAXLINKS    16
#define MAXMSG      (1024*1024)
#define IDN_STRING  "gpib-utils,fakedev,0,1.0\n"
#define FAKE_STB    0x42

struct device {
    const char *name;
    unsigned long max_recv; /* maxRecvSize returned by create_link */
    unsigned long max_send; /* max data in one read response (0=no limit) */
    int delay_ms;           /* delay each read and write by this much */
    int zero_size;          /* writes succeed but report size=0 */
    int oversize;           /* reads ignore requestSize */
    int read_error;         /* reads fail with this error */
    int silent;             /* reads time out after 1.2 * io_timeout */
    /* Handle a command and set reply, or leave it empty if there is none.
     * Return 0 on success, -1 on unknown command. */
    int (*command)(char *cmd, char *reply, int len);
    /* Return status byte, not including the MAV bit. */
    int (*status)(void);
    long lock_lid;          /* link holding the lock (0=unlocked) */
};

static int ics8064_command(char *cmd, char *reply, int len);
static int ics8064_status(void);
static int hp3488_command(char *cmd, char *reply, int len);
static int hp3488_status(void);

static struct device devtab[] = {
    /* well behaved instrument */
    { .name = "inst0",     .max_recv = 1024 },
    /* accepts and returns data in small chunks */
    { .name = "small",     .max_recv = 4, .max_send = 4 },
    /* like small, but each chunk takes a while */
    { .name = "slow",      .max_recv = 4, .max_send = 4, .delay_ms = 600 },
    /* ICS 8064 with old firmware */
    { .name = "zerosize",  .max_recv = 4, .zero_size = 1 },
    /* returns more data than requested */
    { .name = "oversize",  .max_recv = MAXMSG, .oversize = 1 },
    /* accepts and returns large messages */
    { .name = "big",       .max_recv = MAXMSG },
    /* reads fail */
    { .name = "readerr",   .max_recv = 1024, .read_error = VXI11_ERR_ABORT },
    /* never has anything to say, and its clock is 20% slow like an ICS 8065 */
    { .name = "silent",    .max_recv = 1024, .silent = 1 },
    /* ICS 8064 Ethernet-Relay interface */
    { .name = "ics8064",   .max_recv = 1024, .zero_size = 1,
      .command = ics8064_command, .status = ics8064_status },
    /* HP 3488A switch/control unit with 44470 in slot 1 and 44472 in slot 3 */
    { .name = "hp3488",    .max_recv = 1024,
      .command = hp3488_command, .status = hp3488_status },
    /* instruments on the fake GPIB bus, see fakegpib.c */
    { .name = "gpib0,9",   .max_recv = 1024,
      .command = hp3488_command, .status = hp3488_status },
    { .name = "gpib0,15",  .max_recv = 1024 },
    { .name = "gpib0,16,3", .max_recv = 1024 },
    { .name = "gpib0,17",  .max_recv = 1024, .read_error = VXI11_ERR_ABORT },
    { .name = NULL },
};

struct link {
    struct device *dev;     /* NULL if link is not in use */
    char *msg;              /* message received from client */
    size_t len;
    int complete;           /* END was received */
    size_t sent;            /* amount of message returned so far */
};

/* Link ids start at one.  Entry 0 is unused. */
static struct link links[MAXLINKS + 1];

static volatile sig_atomic_t interrupted;

/* defined in vxi11_svc.c */
void device_core_1(struct svc_req *rqstp, SVCXPRT *transp);

/* defined in ics8000_svc.c */
void icsconfig_1(struct svc_req *rqstp, SVCXPRT *transp);

/* Modeled on a real 8064 with firmware version 09.04.21, except that like
 * version 08.01.22, it reports that zero bytes were written on success.
 * State is kept until fakedev exits, not just while a link is open.
 */
static int ics8064_esr; /* event status register */
static int ics8064_ese; /* event status enable register */

#define ESR_CMD_ERR     0x20
#define STB_MAV         0x10
#define STB_ESB         0x20

static int
ics8064_status(void)
{
    return (ics8064_esr & ics8064_ese) ? STB_ESB : 0;
}

static int
ics8064_command(char *cmd, char *reply, int len)
{
    static int relay[16];
    int i, n;

    if (!strcmp(cmd, "*IDN?"))
        snprintf(reply, len, "ICS Electronics, 8064, S/N 000000, "
                 "Rev 00.02 Ver 09.04.21\n");
    else if (!strcmp(cmd, "*TST?"))
        snprintf(reply, len, "0\n");
    else if (!strcmp(cmd, "*ESR?")) {
        snprintf(reply, len, "%d\n", ics8064_esr);
        ics8064_esr = 0;
    } else if (!strcmp(cmd, "*CLS"))
        ics8064_esr = 0;
    else if (sscanf(cmd, "*ESE %d", &n) == 1)
        ics8064_ese = n;
    else if (!strcmp(cmd, "*RST") || !strcmp(cmd, "ROUTE:OPEN:ALL"))
        memset(relay, 0, sizeof(relay));
    else if (sscanf(cmd, "ROUTE:OPEN %d", &n) == 1 && n >= 1 && n <= 16)
        relay[n - 1] = 0;
    else if (sscanf(cmd, "ROUTE:CLOSE %d", &n) == 1 && n >= 1 && n <= 16)
        relay[n - 1] = 1;
    else if (!strcmp(cmd, "ROUTE:CLOSE:STATE?")) {
        for (i = n = 0; i < 16; i++)
            n += snprintf(reply + n, len - n, "  %d%s", relay[i],
                          i < 15 ? "," : "\n");
    } else if (!strcmp(cmd, "STAT:QUES:COND?")) /* digital inputs */
        snprintf(reply, len, "165\n");
    else {
        ics8064_esr |= ESR_CMD_ERR;
        return -1;
    }
    return 0;
}

/* This is based on what hp3488(1) expects, not on a real instrument.
 * It does not check that channel addresses are valid for the card.
 */
#define HP3488_READY    0x10

static int
hp3488_status(void)
{
    return HP3488_READY;
}

static int
hp3488_command(char *cmd, char *reply, int len)
{
    static const int card[] = { 0, 44470, 0, 44472, 0, 0 };
    static int closed[600];
    int n;

    if (!strcmp(cmd, "ID?"))
        snprintf(reply, len, "HP3488A\n");
    else if (sscanf(cmd, "CTYPE %d", &n) == 1 && n >= 1 && n <= 5)
        snprintf(reply, len, "CARD IN #%d %05d\n", n, card[n]);
    else if (sscanf(cmd, "VIEW %d", &n) == 1 && n >= 100 && n < 600)
        snprintf(reply, len, closed[n] ? "CLOSED 0\n" : "OPEN   1\n");
    else if (sscanf(cmd, "OPEN %d", &n) == 1 && n >= 100 && n < 600)
        closed[n] = 0;
    else if (sscanf(cmd, "CLOSE %d", &n) == 1 && n >= 100 && n < 600)
        closed[n] = 1;
    else if (!strcmp(cmd, "TEST"))
        ;
    else
        return -1;
    return 0;
}

static struct link *
_lookup_link(long lid)
{
    if (lid < 1 || lid > MAXLINKS || links[lid].dev == NULL)
        return NULL;
    return &links[lid];
}

static void
_reset_msg(struct link *l)
{
    free(l->msg);
    l->msg = NULL;
    l->len = l->sent = 0;
    l->complete = 0;
}

/* Replace the message in link with a reply to be read by the client.
 */
static void
_set_reply(struct link *l, const char *reply)
{
    _reset_msg(l);
    if ((l->msg = strdup(reply)))
        l->len = strlen(l->msg);
    l->complete = 1;
}

/* Return 0 if link is valid and device is not locked by another link.
 */
static int
_check_link(long lid, struct link **lp)
{
    struct link *l = _lookup_link(lid);

    if (l == NULL)
        return VXI11_ERR_LINKINVAL;
    if (l->dev->lock_lid != 0 && l->dev->lock_lid != lid)
        return VXI11_ERR_LOCKED;
    if (lp)
        *lp = l;
    return 0;
}

static int
_lock(long lid)
{
    int err;

    if ((err = _check_link(lid, NULL)) == 0)
        links[lid].dev->lock_lid = lid;
    return err;
}

Create_LinkResp *
create_link_1_svc(Create_LinkParms *p, struct svc_req *req)
{
    static Create_LinkResp r;
    struct device *dev;
    long lid;

    memset(&r, 0, sizeof(r));
    for (dev = devtab; dev->name != NULL; dev++)
        if (!strcmp(dev->name, p->device))
            break;
    if (dev->name == NULL) {
        r.error = VXI11_ERR_NODEVICE;
        return &r;
    }
    for (lid = 1; lid <= MAXLINKS; lid++)
        if (links[lid].dev == NULL)
            break;
    if (lid > MAXLINKS) {
        r.error = VXI11_ERR_RESOURCES;
        return &r;
    }
    links[lid].dev = dev;
    if (p->lockDevice && (r.error = _lock(lid)) != 0) {
        links[lid].dev = NULL;
        return &r;
    }
    r.lid = lid;
    r.maxRecvSize = dev->max_recv;
    return &r;
}

Device_Error *
destroy_link_1_svc(Device_Link *p, struct svc_req *req)
{
    static Device_Error r;
    struct link *l = _lookup_link(*p);

    if (l == NULL) {
        r.error = VXI11_ERR_LINKINVAL;
        return &r;
    }
    if (l->dev->lock_lid == *p)
        l->dev->lock_lid = 0;
    _reset_msg(l);
    l->dev = NULL;
    r.error = 0;
    return &r;
}

Device_WriteResp *
device_write_1_svc(Device_WriteParms *p, struct svc_req *req)
{
    static Device_WriteResp r;
    struct link *l;
    char *msg;
    size_t len = p->data.data_len;

    memset(&r, 0, sizeof(r));
    if ((r.error = _check_link(p->lid, &l)) != 0)
        return &r;
    if (l->complete)
        _reset_msg(l);
    if (len > l->dev->max_recv || l->len + len > MAXMSG) {
        r.error = VXI11_ERR_PARAMETER;
        return &r;
    }
    if (!(msg = realloc(l->msg, l->len + len + 1))) {
        r.error = VXI11_ERR_RESOURCES;
        return &r;
    }
    if (l->dev->delay_ms > 0)
        usleep(l->dev->delay_ms * 1000);
    if (len > 0)
        memcpy(msg + l->len, p->data.data_val, len);
    l->msg = msg;
    l->len += len;
    l->msg[l->len] = '\0';
    if ((p->flags & VXI11_FLAG_ENDW)) {
        l->complete = 1;
        if (l->dev->command) {
            char reply[128] = "";

            l->msg[strcspn(l->msg, "\r\n")] = '\0';
            if (l->dev->command(l->msg, reply, sizeof(reply)) < 0)
                fprintf(stderr, "fakedev: %s: unknown command: %s\n",
                        l->dev->name, l->msg);
            _set_reply(l, reply);
        } else if (!strncmp(l->msg, "*IDN?", 5))
            _set_reply(l, IDN_STRING);
    }
    r.size = l->dev->zero_size ? 0 : len;
    return &r;
}

Device_ReadResp *
device_read_1_svc(Device_ReadParms *p, struct svc_req *req)
{
    static Device_ReadResp r;
    struct link *l;
    size_t n;
    char *cp;

    memset(&r, 0, sizeof(r));
    if ((r.error = _check_link(p->lid, &l)) != 0)
        return &r;
    if (l->dev->delay_ms > 0)
        usleep(l->dev->delay_ms * 1000);
    if (l->dev->read_error) {
        r.error = l->dev->read_error;
        return &r;
    }
    if (l->dev->silent) {
        usleep(p->io_timeout * 1200);
        r.error = VXI11_ERR_IOTIMEOUT;
        return &r;
    }
    /* A real instrument would wait for io_timeout first */
    if (!l->complete || l->sent == l->len) {
        r.error = VXI11_ERR_IOTIMEOUT;
        return &r;
    }
    n = l->len - l->sent;
    if (!l->dev->oversize) {
        if (n > p->requestSize)
            n = p->requestSize;
        if (l->dev->max_send > 0 && n > l->dev->max_send)
            n = l->dev->max_send;
    }
    r.data.data_val = l->msg + l->sent;
    if ((p->flags & VXI11_FLAG_TERMCHRSET)
            && (cp = memchr(r.data.data_val, p->termChar, n))) {
        n = cp - r.data.data_val + 1;
        r.reason |= VXI11_REASON_CHR;
    }
    r.data.data_len = n;
    l->sent += n;
    if (n == p->requestSize)
        r.reason |= VXI11_REASON_REQCNT;
    if (l->sent == l->len)
        r.reason |= VXI11_REASON_END;
    return &r;
}

Device_ReadStbResp *
device_readstb_1_svc(Device_GenericParms *p, struct svc_req *req)
{
    static Device_ReadStbResp r;
    struct link *l;

    memset(&r, 0, sizeof(r));
    if ((r.error = _check_link(p->lid, &l)) != 0)
        return &r;
    if (l->dev->status) {
        r.stb = l->dev->status();
        if (l->complete && l->sent < l->len)
            r.stb |= STB_MAV;
    } else
        r.stb = FAKE_STB;
    return &r;
}

Device_Error *
device_clear_1_svc(Device_GenericParms *p, struct svc_req *req)
{
    static Device_Error r;
    struct link *l;

    if ((r.error = _check_link(p->lid, &l)) == 0)
        _reset_msg(l);
    return &r;
}

static Device_Error *
_generic(Device_GenericParms *p)
{
    static Device_Error r;

    r.error = _check_link(p->lid, NULL);
    return &r;
}

Device_Error *
device_trigger_1_svc(Device_GenericParms *p, struct svc_req *req)
{
    return _generic(p);
}

Device_Error *
device_remote_1_svc(Device_GenericParms *p, struct svc_req *req)
{
    return _generic(p);
}

Device_Error *
device_local_1_svc(Device_GenericParms *p, struct svc_req *req)
{
    return _generic(p);
}

Device_Error *
device_lock_1_svc(Device_LockParms *p, struct svc_req *req)
{
    static Device_Error r;

    r.error = _lock(p->lid);
    return &r;
}

Device_Error *
device_unlock_1_svc(Device_Link *p, struct svc_req *req)
{
    static Device_Error r;
    struct link *l = _lookup_link(*p);

    if (l == NULL)
        r.error = VXI11_ERR_LINKINVAL;
    else if (l->dev->lock_lid != *p)
        r.error = VXI11_ERR_NOLOCK;
    else {
        l->dev->lock_lid = 0;
        r.error = 0;
    }
    return &r;
}

static Device_Error *
_notsupp(void)
{
    static Device_Error r = { .error = VXI11_ERR_NOTSUPP };

    return &r;
}

Device_Error *
device_enable_srq_1_svc(Device_EnableSrqParms *p, struct svc_req *req)
{
    return _notsupp();
}

Device_Error *
create_intr_chan_1_svc(Device_RemoteFunc *p, struct svc_req *req)
{
    return _notsupp();
}

Device_Error *
destroy_intr_chan_1_svc(void *p, struct svc_req *req)
{
    return _notsupp();
}

Device_Error *
device_abort_1_svc(Device_Link *p, struct svc_req *req)
{
    return _notsupp();
}

Device_DocmdResp *
device_docmd_1_svc(Device_DocmdParms *p, struct svc_req *req)
{
    static Device_DocmdResp r;

    memset(&r, 0, sizeof(r));
    r.error = VXI11_ERR_NOTSUPP;
    return &r;
}

static void
_loopback(struct sockaddr_in *sin, int port)
{
    memset(sin, 0, sizeof(*sin));
    sin->sin_family = AF_INET;
    sin->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sin->sin_port = htons(port);
}

/* Return 1 if something is accepting connections on port.
 */
static int
_port_in_use(int port)
{
    struct sockaddr_in sin;
    int fd, res;

    if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
        return 0;
    _loopback(&sin, port);
    res = connect(fd, (struct sockaddr *)&sin, sizeof(sin));
    close(fd);
    return (res == 0);
}

/* Don't interfere with a real server.  If the registered server is gone,
 * assume it was a fakedev that was killed, and clean up after it.
 */
static void
_check_registration(u_long prog, u_long vers)
{
    struct sockaddr_in sin;
    int port;

    _loopback(&sin, 0);
    if ((port = pmap_getport(&sin, prog, vers, IPPROTO_TCP)) == 0)
        return;
    if (_port_in_use(port)) {
        fprintf(stderr, "fakedev: another VXI-11 server is running\n");
        exit(EXIT_SKIP);
    }
    pmap_unset(prog, vers);
}

static void
_register(SVCXPRT *transp, u_long prog, u_long vers,
          void (*dispatch)(struct svc_req *, SVCXPRT *))
{
    if (!svc_register(transp, prog, vers, dispatch, IPPROTO_TCP)) {
        fprintf(stderr, "fakedev: could not register with rpcbind "
                "(is there a stale registration owned by another user?)\n");
        exit(1);
    }
}

static void
_start_server(void)
{
    struct sockaddr_in sin;
    SVCXPRT *transp;
    int fd;

    /* Is rpcbind running? */
    if (!_port_in_use(PMAPPORT)) {
        fprintf(stderr, "fakedev: rpcbind is not running\n");
        exit(EXIT_SKIP);
    }
    _check_registration(DEVICE_CORE, DEVICE_CORE_VERSION);
    _check_registration(ICSCONFIG, ICSCONFIG_VERSION);

    _loopback(&sin, 0);
    if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0
            || bind(fd, (struct sockaddr *)&sin, sizeof(sin)) < 0
            || listen(fd, 8) < 0
            || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
        perror("fakedev: socket");
        exit(1);
    }
    if (!(transp = svctcp_create(fd, 0, 0))) {
        fprintf(stderr, "fakedev: could not create RPC server\n");
        exit(1);
    }
    /* Both services share one port. */
    _register(transp, DEVICE_CORE, DEVICE_CORE_VERSION, device_core_1);
    _register(transp, ICSCONFIG, ICSCONFIG_VERSION, icsconfig_1);
}

static void
_signal_handler(int sig)
{
    interrupted = sig;
}

/* Handle requests until command exits.  Return its exit code.
 */
static int
_serve(pid_t pid)
{
    struct pollfd *fds;
    int n, nfds, status;

    for (;;) {
        if (waitpid(pid, &status, WNOHANG) == pid)
            return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
        if (interrupted) {
            kill(pid, SIGTERM);
            waitpid(pid, &status, 0);
            return 1;
        }
        /* svc_getreq_poll() may change svc_pollfd so give it a copy */
        nfds = svc_max_pollfd;
        if (!(fds = calloc(nfds + 1, sizeof(fds[0])))) {
            perror("fakedev");
            kill(pid, SIGTERM);
            return 1;
        }
        memcpy(fds, svc_pollfd, nfds * sizeof(fds[0]));
        if ((n = poll(fds, nfds, 50)) > 0)
            svc_getreq_poll(fds, n);
        free(fds);
    }
}

int
main(int argc, char *argv[])
{
    pid_t pid;
    int rc;

    if (argc < 2) {
        fprintf(stderr, "Usage: fakedev command [args...]\n");
        exit(1);
    }
    signal(SIGINT, _signal_handler);
    signal(SIGTERM, _signal_handler);
    signal(SIGPIPE, SIG_IGN);

    _start_server();

    if ((pid = fork()) < 0) {
        perror("fakedev: fork");
        rc = 1;
    } else if (pid == 0) {
        signal(SIGINT, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        execvp(argv[1], &argv[1]);
        fprintf(stderr, "fakedev: %s: %s\n", argv[1], strerror(errno));
        _exit(127);
    } else
        rc = _serve(pid);

    svc_unregister(DEVICE_CORE, DEVICE_CORE_VERSION);
    svc_unregister(ICSCONFIG, ICSCONFIG_VERSION);
    return rc;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
