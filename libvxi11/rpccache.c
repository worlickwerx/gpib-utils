/* This file is part of gpib-utils.
   For details, see http://sourceforge.net/projects/gpib-utils.
  
   Copyright (C) 2001-2011 Jim Garlick <garlick.jim@gmail.com>
  
   gpib-utils is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
  
   gpib-utils is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.
  
   You should have received a copy of the GNU General Public License
   along with gpib-utils; if not, write to the Free Software Foundation, 
   Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA */

/* rpccache.c - cache RPC connections for reuse */

#if HAVE_CONFIG_H
#include <config.h>
#endif
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/param.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#define PORTMAP /* needed for clnttcp_create() proto on solaris 11 */
#include <rpc/rpc.h>
#include <rpc/pmap_prot.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <sys/time.h>

#include "rpccache.h"

static int rpccache_debug = 0;

#define CLNT_CACHE_MAGIC 0x346abefa
struct clnt_cache_struct {
    int magic;
    enum { CLNT_CREATE, CLNTTCP_CREATE } type;
    union { 
        struct clnt_create_parms {
            char host[MAXHOSTNAMELEN];
            u_long prog;
            u_long vers;
        } c;
        struct clnttcp_create_parms {
            struct sockaddr_in addr;
            int sock;
            u_int sendsz;
            u_int recvsz;
            u_long prog;
            u_long vers;
        } t;
    } u;
    CLIENT *clnt;
    int usecount;
    struct clnt_cache_struct *next;
};
static struct clnt_cache_struct *clnt_cache = NULL;

/* Limits on finding and connecting to a server (seconds) */
#define LOOKUP_RETRY        1
#define LOOKUP_TIMEOUT      5
#define CONNECT_TIMEOUT     10

/* Look up the TCP port for prog, vers.  addr->sin_port is overwritten.
 * Return 0 on failure with rpc_createerr set.
 */
static u_short
_lookup_port(struct sockaddr_in *addr, u_long prog, u_long vers)
{
    struct timeval retry = { LOOKUP_RETRY, 0 };
    struct timeval timeout = { LOOKUP_TIMEOUT, 0 };
    struct pmap parms;
    u_short port = 0;
    int sock = RPC_ANYSOCK;
    CLIENT *clnt;
    enum clnt_stat stat;

    addr->sin_port = htons(PMAPPORT);
    if (!(clnt = clntudp_create(addr, PMAPPROG, PMAPVERS, retry, &sock)))
        return 0;
    parms.pm_prog = prog;
    parms.pm_vers = vers;
    parms.pm_prot = IPPROTO_TCP;
    parms.pm_port = 0;
    stat = clnt_call(clnt, PMAPPROC_GETPORT, (xdrproc_t)xdr_pmap,
                     (caddr_t)&parms, (xdrproc_t)xdr_u_short,
                     (caddr_t)&port, timeout);
    if (stat != RPC_SUCCESS) {
        rpc_createerr.cf_stat = RPC_PMAPFAILURE;
        clnt_geterr(clnt, &rpc_createerr.cf_error);
        port = 0;
    } else if (port == 0)
        rpc_createerr.cf_stat = RPC_PROGNOTREGISTERED;
    clnt_destroy(clnt);
    return port;
}

/* Connect to addr with a timeout.
 * Return -1 on failure with rpc_createerr set.
 */
static int
_connect_timed(struct sockaddr_in *addr)
{
    struct pollfd pfd;
    int fd, flags, n;
    int err = 0;
    socklen_t len = sizeof(err);

    if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
        goto syserr;
    if ((flags = fcntl(fd, F_GETFL)) < 0
            || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        goto syserr;
    if (connect(fd, (struct sockaddr *)addr, sizeof(*addr)) < 0) {
        if (errno != EINPROGRESS)
            goto syserr;
        pfd.fd = fd;
        pfd.events = POLLOUT;
        while ((n = poll(&pfd, 1, CONNECT_TIMEOUT * 1000)) < 0
                && errno == EINTR)
            ;
        if (n < 0)
            goto syserr;
        if (n == 0) {
            errno = ETIMEDOUT;
            goto syserr;
        }
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0)
            goto syserr;
        if (err != 0) {
            errno = err;
            goto syserr;
        }
    }
    if (fcntl(fd, F_SETFL, flags) < 0)
        goto syserr;
    return fd;
syserr:
    rpc_createerr.cf_stat = RPC_SYSTEMERROR;
    rpc_createerr.cf_error.re_errno = errno;
    if (fd >= 0)
        close(fd);
    return -1;
}

CLIENT *
clnt_create_simple(const char *host, u_long prog, u_long vers)
{
    struct addrinfo hints, *res;
    struct sockaddr_in addr;
    CLIENT *clnt;
    u_short port;
    int fd;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, NULL, &hints, &res) != 0) {
        rpc_createerr.cf_stat = RPC_UNKNOWNHOST;
        return NULL;
    }
    memcpy(&addr, res->ai_addr, sizeof(addr));
    freeaddrinfo(res);

    if ((port = _lookup_port(&addr, prog, vers)) == 0)
        return NULL;
    addr.sin_port = htons(port);
    if ((fd = _connect_timed(&addr)) < 0)
        return NULL;
    if (!(clnt = clnttcp_create(&addr, prog, vers, &fd, 0, 0))) {
        close(fd);
        return NULL;
    }
    /* clnt_destroy() should close fd */
    clnt_control(clnt, CLSET_FD_CLOSE, NULL);
    return clnt;
}

CLIENT *
clnt_create_cached(const char *host, u_long prog, u_long vers)
{
    CLIENT *clnt;
    struct clnt_cache_struct *cp, *new;

    for (cp = clnt_cache; cp != NULL; cp = cp->next) {
        assert(cp->magic == CLNT_CACHE_MAGIC);
        if (cp->type == CLNT_CREATE
                && !strcmp(cp->u.c.host, host) 
                && cp->u.c.prog == prog && cp->u.c.vers == vers) {
            cp->usecount++;
            if (rpccache_debug)
                fprintf(stderr, "DBG clnt_create_cached = %p (count=%d)\n", 
                        cp->clnt, cp->usecount);
            return cp->clnt;
        }
    }
    if ((clnt = clnt_create_simple(host, prog, vers))) {
        if ((new = malloc(sizeof(struct clnt_cache_struct)))) {
            new->magic = CLNT_CACHE_MAGIC;
            new->type = CLNT_CREATE;
            strncpy(new->u.c.host, host, MAXHOSTNAMELEN);
            new->u.c.host[MAXHOSTNAMELEN - 1] = '\0';
            new->u.c.prog = prog;
            new->u.c.vers = vers;
            new->clnt = clnt;
            new->usecount = 1;
            new->next = clnt_cache;
            clnt_cache = new;
            if (rpccache_debug)
                fprintf(stderr, "DBG clnt_create_cached = %p (new)\n", clnt);
        }
    } else
        if (rpccache_debug)
            fprintf(stderr, "DBG clnt_create_cached = NULL\n");
    return clnt;
}

CLIENT *
clnttcp_create_cached(struct sockaddr_in *addr, u_long prog, u_long vers,
                      int *sockp, u_int sendsz, u_int recvsz)
{
    CLIENT *clnt;
    struct clnt_cache_struct *cp, *new;
    int savesock = *sockp;

    for (cp = clnt_cache; cp != NULL; cp = cp->next) {
        assert(cp->magic == CLNT_CACHE_MAGIC);
        if (cp->type == CLNTTCP_CREATE
                && cp->u.t.addr.sin_port        == addr->sin_port
                && cp->u.t.addr.sin_addr.s_addr == addr->sin_addr.s_addr
                && cp->u.t.sock == savesock
                && cp->u.t.sendsz == sendsz && cp->u.t.recvsz == recvsz
                && cp->u.t.prog == prog && cp->u.t.vers == vers) {
            cp->usecount++;
            if (rpccache_debug)
                fprintf(stderr, "DBG clnttcp_create_cached (addr=%s:%d, ...) "
                        " = %p (count=%d)\n", inet_ntoa(addr->sin_addr), 
                        ntohs(addr->sin_port), cp->clnt, cp->usecount);
            return cp->clnt;
        }
    }
    if ((clnt = clnttcp_create(addr, prog, vers, sockp, sendsz, recvsz))) {
        if ((new = malloc(sizeof(struct clnt_cache_struct)))) {
            new->magic = CLNT_CACHE_MAGIC;
            new->type = CLNTTCP_CREATE;
            new->u.t.addr.sin_port         = addr->sin_port;
            new->u.t.addr.sin_addr.s_addr  = addr->sin_addr.s_addr;
            new->u.t.sock = savesock;
            new->u.t.sendsz = sendsz;
            new->u.t.recvsz = recvsz;
            new->u.t.prog = prog;
            new->u.t.vers = vers;
            new->clnt = clnt;
            new->usecount = 1;
            new->next = clnt_cache;
            clnt_cache = new;
            if (rpccache_debug)
                fprintf(stderr, "DBG clnttcp_create_cached (addr %s:%d, ...) "
                        "= %p (new)\n", inet_ntoa(addr->sin_addr), 
                        htons(addr->sin_port), clnt);
        }
    } else
        if (rpccache_debug)
            fprintf(stderr, "DBG clnttcp_create_cached (addr %s:%d, ...) = "
                    "NULL\n", inet_ntoa(addr->sin_addr), htons(addr->sin_port));
    return clnt;
}

void
clnt_destroy_cached(CLIENT *clnt)
{
    struct clnt_cache_struct *cp, *prev = NULL;

    for (cp = clnt_cache; cp != NULL; cp = cp->next) {
        assert(cp->magic == CLNT_CACHE_MAGIC);
        if (cp->clnt == clnt) {
                if (--cp->usecount == 0) {
                    if (rpccache_debug)
                        printf("DBG clnt_destroy_cached (%p) (last use)\n", 
                                clnt);
                    clnt_destroy(clnt);
                    if (prev == NULL)
                        clnt_cache = cp->next;
                    else
                        prev->next = cp->next;
                    memset(cp, 0, sizeof(struct clnt_cache_struct));
                    free(cp);
                } else
                    if (rpccache_debug)
                        printf("DBG clnt_destroy_cached (%p) (count=%d)\n", 
                                cp->clnt, cp->usecount);
                return;
        }
        prev = cp;
    }
    if (rpccache_debug)
        fprintf(stderr, "DBG clnt_destroy_cached (%p) (uncached)\n", clnt);
    clnt_destroy(clnt); /* non-cached */
}

void
set_rpccache_debug(int doDebug)
{
    rpccache_debug = doDebug;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
