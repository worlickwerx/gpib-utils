/* rpccache.c - cache RPC connections for reuse */

/* Create a TCP client for prog, vers on host.  This is like clnt_create(3),
 * except that it asks the portmapper for the port using the portmap version 2
 * protocol over UDP, and connects with a timeout.  The libtirpc version
 * tries rpcbind version 4 over TCP, which hangs with some instruments.
 */
CLIENT *clnt_create_simple(const char *host, u_long prog, u_long vers);

CLIENT *clnt_create_cached(const char *host, u_long prog, u_long vers);

CLIENT *      clnttcp_create_cached(struct sockaddr_in *addr, u_long prog, 
                                    u_long vers, int *sockp, u_int sendsz, 
                                    u_int recvsz);

void          clnt_destroy_cached(CLIENT *clnt);

void          set_rpccache_debug(int doDebug);

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
