/* This file is part of gpib-utils.
   For details, see http://sourceforge.net/projects/gpib-utils.

   Copyright (C) 2005-2009 Jim Garlick <garlick.jim@gmail.com>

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

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>

#include "util.h"

extern char *prog;

/* read to expected length or EOF */
int
read_all(int fd, void *buf, int len)
{
    int n;
    int bc = 0;

    do {
        do {
            n = read(fd, (char *)buf + bc, len - bc);
        } while (n < 0 && errno == EINTR);
        if (n > 0)
            bc += n;
    } while (n > 0 && bc < len);

    return bc;
}

int
write_all(int fd, void *buf, int len)
{
    int n;
    int bc = 0;

    do {
        do {
            n = write(fd, (char *)buf + bc, len - bc);
        } while (n < 0 && errno == EINTR);
        if (n > 0)
            bc += n;
    } while (n > 0 && bc < len);

    return bc;
}

static void _zap_trailing_whitespace(char *s)
{
    char *p = s + strlen(s) - 1;

    while (p >= s && isspace(*p))
        *p-- = '\0';
}

char *
xreadline(char *prompt, char *buf, int buflen)
{
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, buflen, stdin) == NULL)
        return NULL;
    _zap_trailing_whitespace(buf);
    return buf;
}

void *
xmalloc(size_t size)
{
    void *new = malloc(size);

    if (!new) {
        fprintf(stderr, "%s: out of memory\n", prog);
        exit(1);
    }
    return new;
}

void *
xzmalloc(size_t size)
{
    void *new = calloc(1, size);

    if (!new) {
        fprintf(stderr, "%s: out of memory\n", prog);
        exit(1);
    }
    return new;
}

char *
xstrdup(const char *str)
{
    char *new = strdup(str);

    if (!new) {
        fprintf(stderr, "%s: out of memory\n", prog);
        exit(1);
    }
    return new;
}

char *
xstrcpyprint(char *str)
{
    char *cpy = xmalloc(strlen(str)*2 + 1);
    int i;

    *cpy = '\0';
    for (i = 0; i < strlen(str); i++) {
        if (str[i] == '\n')
            strcat(cpy, "\\n");
        else if (str[i] == '\r')
            strcat(cpy, "\\r");
        else
            strncat(cpy, &str[i], 1);
    }
    return cpy;
}

char *
findstr(strtab_t *tab, int num)
{
    strtab_t *tp;
    static char tmpbuf[64];
    char *res = tmpbuf;

    (void)sprintf(tmpbuf, "unknown code %d", num);
    for (tp = &tab[0]; tp->str; tp++) {
        if (tp->num == num) {
            res = tp->str;
            break;
        }
    }
    return res;
}

/*
 * lsd_* functions are needed by hash.c, hostlist.c, etc.
 */

void
lsd_fatal_error(char *file, int line, char *mesg)
{
    fprintf(stderr, "%s: fatal error: %s: %s::%d: %s",
                    prog, mesg, file, line, strerror(errno));
    exit(1);
}

void *
lsd_nomem_error(char *file, int line, char *mesg)
{
    fprintf(stderr, "%s: out of memory: %s: %s::%d",
                    prog, mesg, file, line);
    exit(1);
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
