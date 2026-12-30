/* tnumlist.c - test number list parser */

#if HAVE_CONFIG_H
#include "config.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libutil/numlist.h"

#define MAX 599

char *prog = "tnumlist";

/* If expected is NULL, parsing should fail. */
static const struct {
    const char *input;
    const char *expected;
} tests[] = {
    /* numbers */
    { "3",                          "3" },
    { "0",                          "0" },
    { "599",                        "599" },
    { "01",                         "1" },
    { "00000599",                   "599" },
    { "1,2,5",                      "1 2 5" },
    { "3,1,3",                      "3 1 3" },

    /* ranges */
    { "1-4",                        "1 2 3 4" },
    { "0-2",                        "0 1 2" },
    { "4-4",                        "4" },
    { "8-11",                       "8 9 10 11" },
    { "598-599",                    "598 599" },
    { "1,5-7,16",                   "1 5 6 7 16" },
    { "3-4,1-2",                    "3 4 1 2" },
    { "1-3,2-3",                    "1 2 3 2 3" },

    /* spaces before an element */
    { " 1",                         "1" },
    { "1, 5",                       "1 5" },
    { "1,\t5",                      "1 5" },
    { "1,  [2]",                    "1 2" },

    /* brackets */
    { "[1]",                        "1" },
    { "[1-3]",                      "1 2 3" },
    { "[1,3-4]",                    "1 3 4" },
    { "[101-102],[201-202]",        "101 102 201 202" },
    { "1,[3-4],6",                  "1 3 4 6" },

    /* brackets with a prefix */
    { "1[0]",                       "10" },
    { "1[00]",                      "100" },
    { "1[00-02,10]",                "100 101 102 110" },
    { "1[08-11]",                   "108 109 110 111" },
    { "1[9-11]",                    "19 110 111" },
    { "12[3-4]",                    "123 124" },
    { "0[1-2]",                     "1 2" },
    { "5[98-99]",                   "598 599" },
    { "1[1],2,3[4-5]",              "11 2 34 35" },

    /* missing or extra separators */
    { "",                           NULL },
    { " ",                          NULL },
    { ",",                          NULL },
    { "1,",                         NULL },
    { ",1",                         NULL },
    { "1,,2",                       NULL },
    { "1 2",                        NULL },
    { "[1][2]",                     NULL },
    { "[1]2",                       NULL },

    /* not a number */
    { "foo",                        NULL },
    { "1foo",                       NULL },
    { "a",                          NULL },
    { "+1",                         NULL },
    { "0x1",                        NULL },
    { "1.5",                        NULL },
    { "\xff",                       NULL },

    /* spaces in the wrong place */
    { "1 ",                         NULL },
    { "1 ,2",                       NULL },
    { "1 -2",                       NULL },
    { "1- 2",                       NULL },
    { "[ 1]",                       NULL },
    { "[1 ]",                       NULL },
    { "[1] ",                       NULL },
    { "[1, 2]",                     NULL },
    { "1 [2]",                      NULL },

    /* bad ranges */
    { "-",                          NULL },
    { "-1",                         NULL },
    { "1-",                         NULL },
    { "1--2",                       NULL },
    { "1-2-3",                      NULL },
    { "3-1",                        NULL },
    { "1-2[3]",                     NULL },
    { "[1-3]-5",                    NULL },

    /* bad brackets */
    { "[",                          NULL },
    { "]",                          NULL },
    { "[1-3",                       NULL },
    { "1-3]",                       NULL },
    { "[]",                         NULL },
    { "1[]",                        NULL },
    { "1[2",                        NULL },
    { "[1,]",                       NULL },
    { "[,1]",                       NULL },
    { "[1,,2]",                     NULL },
    { "[1-]",                       NULL },
    { "[-1]",                       NULL },
    { "[3-1]",                      NULL },
    { "1[3-1]",                     NULL },
    { "[[1]]",                      NULL },
    { "1[2[3]]",                    NULL },

    /* too large */
    { "600",                        NULL },
    { "599-600",                    NULL },
    { "1-600",                      NULL },
    { "1,600",                      NULL },
    { "6[00-01]",                   NULL },
    { "1[99-100]",                  NULL },
    { "1-99999999",                 NULL },

    /* too many digits, including some that would be 1 or 2 if they overflowed */
    { "000000599",                  NULL },
    { "99999999999999999999",       NULL },
    { "4294967297",                 NULL },
    { "18446744073709551617",       NULL },
    { "1-18446744073709551618",     NULL },
    { "18446744073709551616[1]",    NULL },
    { "[18446744073709551617]",     NULL },
    { "99999999[99999999]",         NULL },
};

int
main(int argc, char *argv[])
{
    int count = sizeof(tests) / sizeof(tests[0]);
    int fail_count = 0;
    int i, j;

    for (i = 0; i < count; i++) {
        const char *expected = tests[i].expected ? tests[i].expected : "error";
        int *list = numlist_create(tests[i].input, MAX);
        char result[256] = "";

        if (!list)
            strcpy(result, "error");
        for (j = 0; list && list[j] != -1; j++)
            snprintf(result + strlen(result), sizeof(result) - strlen(result),
                     "%s%d", j > 0 ? " " : "", list[j]);
        free(list);
        if (!strcmp(result, expected))
            printf("ok %d - \"%s\"\n", i + 1, tests[i].input);
        else {
            printf("not ok %d - \"%s\"\n", i + 1, tests[i].input);
            printf("# expected: %s\n#   actual: %s\n", expected, result);
            fail_count++;
        }
    }
    printf("1..%d\n", count);
    return fail_count > 0 ? 1 : 0;
}

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
