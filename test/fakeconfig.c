/* fakeconfig.c - fake ICS 8065 configuration service, part of fakedev */

/* Like the real thing, there is an active configuration that can be read and
 * modified, and a copy in "flash" that is loaded on boot.  They start out the
 * same.  The initial configuration is from a real 8065, except that the serial
 * number and addresses were changed.
 *
 * Procedures that libics does not use fail with ICS_ERROR_UNSUPPORTED.
 */

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <rpc/rpc.h>

#include "ics8000.h"
#include "ics.h"

/* See IP-note in ics8000.x */
#define IP(a,b,c,d) ((a) | (b) << 8 | (c) << 16 | (unsigned int)(d) << 24)

#define IDENT "ICS Electronics, 8065, 000000, 00.15, 080505"

#define MAXNAME 64

/* N.B. ics8000.h defines a macro for each procedure name (hostname, netmask,
 * etc) so those can't be used here.
 */
struct config {
    char if_name[MAXNAME];
    char host_name[MAXNAME];
    unsigned int static_ip;
    unsigned int ip;
    unsigned int ip_mask;
    unsigned int ip_gateway;
    unsigned int timeout;
    unsigned int keepalive_time;
    unsigned int gpib_addr;
    unsigned int controller;
    unsigned int ren;
};

#define INITIAL_CONFIG { \
    .if_name = "gpib0", \
    .host_name = "gpib-gw", \
    .static_ip = 1, \
    .ip = IP(192, 0, 2, 10), \
    .ip_mask = IP(255, 255, 255, 0), \
    .ip_gateway = IP(192, 0, 2, 1), \
    .timeout = 120, \
    .keepalive_time = 120, \
    .gpib_addr = 0, \
    .controller = 1, \
    .ren = 1, \
}

static struct config active = INITIAL_CONFIG;
static struct config flash = INITIAL_CONFIG;

/* These are made up. */
static const struct config factory = {
    .if_name = "gpib0",
    .host_name = "factory",
    .static_ip = 0,
    .ip = IP(192, 0, 2, 254),
    .ip_mask = IP(255, 255, 255, 0),
    .ip_gateway = IP(192, 0, 2, 1),
    .timeout = 60,
    .keepalive_time = 60,
    .gpib_addr = 0,
    .controller = 1,
    .ren = 1,
};

static unsigned int errlog[] = { 3, 11 };
static int errlog_count = 2;

/* Read or write an integer setting.  Return error code.
 */
static unsigned int
_access_int(unsigned int action, unsigned int *setting, unsigned int new,
            unsigned int max, unsigned int *result)
{
    if (action == ICS_WRITE) {
        if (new > max)
            return ICS_ERROR_PARAMETER;
        *setting = new;
    } else if (action != ICS_READ)
        return ICS_ERROR_PARAMETER;
    *result = *setting;
    return 0;
}

/* Read or write a string setting.  Return error code.
 */
static unsigned int
_access_name(unsigned int action, char *setting, char *new, unsigned int len,
             char **result, unsigned int *result_len)
{
    if (action == ICS_WRITE) {
        if (len >= MAXNAME)
            return ICS_ERROR_PARAMETER;
        memcpy(setting, new, len);
        setting[len] = '\0';
    } else if (action != ICS_READ)
        return ICS_ERROR_PARAMETER;
    *result = setting;
    *result_len = strlen(setting);
    return 0;
}

#define INT_PROC(proc, type, member, setting, max) \
type##_Resp * \
proc##_1_svc(type##_Parms *p, struct svc_req *req) \
{ \
    static type##_Resp r; \
    memset(&r, 0, sizeof(r)); \
    r.error = _access_int(p->action, &active.setting, p->member, max, \
                          &r.member); \
    return &r; \
}

#define NAME_PROC(proc, type, setting) \
type##_Resp * \
proc##_1_svc(type##_Parms *p, struct svc_req *req) \
{ \
    static type##_Resp r; \
    memset(&r, 0, sizeof(r)); \
    r.error = _access_name(p->action, active.setting, p->name.name_val, \
                           p->name.name_len, &r.name.name_val, \
                           &r.name.name_len); \
    return &r; \
}

#define UNSUPPORTED_PROC(proc, type) \
type##_Resp * \
proc##_1_svc(type##_Parms *p, struct svc_req *req) \
{ \
    static type##_Resp r = { .error = ICS_ERROR_UNSUPPORTED }; \
    return &r; \
}

#define ACTION_PROC(proc, type, action) \
type##_Resp * \
proc##_1_svc(void *p, struct svc_req *req) \
{ \
    static type##_Resp r; \
    action; \
    return &r; \
}

NAME_PROC(interface_name, Int_Name, if_name)
NAME_PROC(hostname, Hostname, host_name)

INT_PROC(comm_timeout, Comm_Timeout, timeout, timeout, ~0U)
INT_PROC(static_ip_mode, Static_IP, mode, static_ip, 1)
INT_PROC(ip_number, IP_Number, ip, ip, ~0U)
INT_PROC(netmask, Netmask, ip, ip_mask, ~0U)
INT_PROC(gateway, Gateway, ip, ip_gateway, ~0U)
INT_PROC(keepalive, Keepalive, time, keepalive_time, ~0U)
INT_PROC(gpib_address, Gpib_Addr, address, gpib_addr, 30)
INT_PROC(system_controller, Sys_Control, controller, controller, 1)
INT_PROC(ren_mode, Ren, ren, ren, 1)

ACTION_PROC(reload_config, Reload_Config, active = flash)
ACTION_PROC(reload_factory, Reload_Factory, flash = factory)
ACTION_PROC(commit_config, Commit_Config, flash = active)
ACTION_PROC(reboot, Reboot, active = flash)

UNSUPPORTED_PROC(rpc_port_number, Rpc_Port)
UNSUPPORTED_PROC(core_port_number, Core_Port)
UNSUPPORTED_PROC(abort_port_number, Abort_Port)
UNSUPPORTED_PROC(config_port_number, Config_Port)
UNSUPPORTED_PROC(eos_8_bit_mode, Eos_8bit)
UNSUPPORTED_PROC(auto_eos_mode, Auto_Eos)
UNSUPPORTED_PROC(eos_active, Eos_Active)
UNSUPPORTED_PROC(eos_char, Eos_Char)

Idn_Resp *
idn_string_1_svc(void *p, struct svc_req *req)
{
    static Idn_Resp r;

    r.idn.idn_val = IDENT;
    r.idn.idn_len = strlen(IDENT);
    return &r;
}

/* Reading the error log clears it.
 */
Error_Log_Resp *
error_logger_1_svc(void *p, struct svc_req *req)
{
    static Error_Log_Resp r;

    memset(&r, 0, sizeof(r));
    r.count = errlog_count;
    memcpy(r.errors, errlog, errlog_count * sizeof(errlog[0]));
    errlog_count = 0;
    return &r;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
