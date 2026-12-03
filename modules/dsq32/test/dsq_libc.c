/* SPDX-License-Identifier: GPL-3.0-only */
/* A module links against nothing: these are here in case the compiler calls them for a struct
 * copy or a cleared array. Weak, so a toolchain library that has them wins. */
typedef __SIZE_TYPE__ dsq_size_t;

__attribute__((weak)) void *memset(void *d, int c, dsq_size_t n)
{
    volatile unsigned char *p = (volatile unsigned char *)d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

__attribute__((weak)) void *memcpy(void *d, const void *s, dsq_size_t n)
{
    volatile unsigned char *p = (volatile unsigned char *)d;
    const unsigned char *q = (const unsigned char *)s;
    while (n--) *p++ = *q++;
    return d;
}

__attribute__((weak)) void *memmove(void *d, const void *s, dsq_size_t n)
{
    volatile unsigned char *p = (volatile unsigned char *)d;
    const unsigned char *q = (const unsigned char *)s;
    if (p < q) while (n--) *p++ = *q++;
    else { p += n; q += n; while (n--) *--p = *--q; }
    return d;
}
