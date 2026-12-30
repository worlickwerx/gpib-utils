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


/* Parse a comma-separated list of non-negative numbers.  Each element may be:
 *
 *   3            a number
 *   3-5          a range
 *   [3-5,9]      numbers and ranges in brackets
 *   1[03-05,09]  the same with a prefix, meaning 103,104,105,109
 *
 * Spaces are allowed before an element.  The order is preserved, and
 * duplicates are allowed.
 *
 * Return an array of numbers terminated by -1, which the caller must free.
 * If the list is empty or not valid, or if it contains a number greater than
 * 'max', return NULL.
 */
int *numlist_create(const char *s, int max);

/*
 * vi:tabstop=4 shiftwidth=4 expandtab
 */
