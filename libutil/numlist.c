/* This file is part of gpib-utils.
   For details, see http://sourceforge.net/projects/gpib-utils.

   Copyright (C) 2026 Jim Garlick <garlick.jim@gmail.com>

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
#include <stdlib.h>
#include <ctype.h>

#include "util.h"
#include "numlist.h"

/* Numbers can't have more digits than this, so there is no risk of overflow
 * even when a prefix is added (assuming long long is 64 bits).
 */
#define MAXDIGITS   8

struct parser {
    const char *p;  /* current position */
    int max;
    int *list;      /* if NULL, just count */
    int count;
};

/* Parse a number, storing its value and number of digits.
 */
static int
_parse_number(struct parser *ps, long long *value, int *digits)
{
    *value = 0;
    *digits = 0;
    while (isdigit((unsigned char)*ps->p)) {
        if (++(*digits) > MAXDIGITS)
            return -1;
        *value = *value * 10 + (*ps->p++ - '0');
    }
    return *digits > 0 ? 0 : -1;
}

/* Append the digits of n to prefix.  Pad n with zeros to width.
 */
static long long
_add_prefix(long long prefix, long long n, int width)
{
    long long scale = 1;

    while (width-- > 0 || scale <= n)
        scale *= 10;
    return prefix * scale + n;
}

/* Parse the rest of a number or range that starts with lo.
 */
static int
_parse_range(struct parser *ps, long long prefix, long long lo, int width)
{
    long long n, hi = lo;
    int digits;

    if (*ps->p == '-') {
        ps->p++;
        if (_parse_number(ps, &hi, &digits) < 0 || hi < lo)
            return -1;
    }
    for (n = lo; n <= hi; n++) {
        long long value = _add_prefix(prefix, n, width);

        if (value > ps->max)
            return -1;
        if (ps->list)
            ps->list[ps->count] = value;
        ps->count++;
    }
    return 0;
}

static int
_parse_brackets(struct parser *ps, long long prefix)
{
    long long lo;
    int width;

    do {
        ps->p++; /* skip [ or , */
        if (_parse_number(ps, &lo, &width) < 0
                || _parse_range(ps, prefix, lo, width) < 0)
            return -1;
    } while (*ps->p == ',');
    if (*ps->p++ != ']')
        return -1;
    return 0;
}

static int
_parse_list(struct parser *ps)
{
    long long n;
    int width;

    for (;;) {
        while (isspace((unsigned char)*ps->p))
            ps->p++;
        if (*ps->p == '[') {
            if (_parse_brackets(ps, 0) < 0)
                return -1;
        } else {
            if (_parse_number(ps, &n, &width) < 0)
                return -1;
            if (*ps->p == '[') {
                if (_parse_brackets(ps, n) < 0)
                    return -1;
            } else if (_parse_range(ps, 0, n, width) < 0)
                return -1;
        }
        if (*ps->p == '\0')
            return 0;
        if (*ps->p++ != ',')
            return -1;
    }
}

int *
numlist_create(const char *s, int max)
{
    struct parser ps = { .p = s, .max = max };
    int *list;

    /* count first, then fill in the list */
    if (_parse_list(&ps) < 0)
        return NULL;
    list = xmalloc((ps.count + 1) * sizeof(list[0]));
    ps.p = s;
    ps.count = 0;
    ps.list = list;
    (void)_parse_list(&ps);
    list[ps.count] = -1;
    return list;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
