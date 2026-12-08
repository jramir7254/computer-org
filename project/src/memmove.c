/* memmove() for the board build, in place of the C library's.

   The only caller is the chip's start-up code (crt0), which copies the
   starting values of the initialized variables (.data) from flash to RAM.
   The library's memmove() takes 66 bytes of flash; this one copies the same
   bytes, either way round when the two areas overlap, in about half that.
   The PC test doesn't build this file: it uses the PC's own memmove(). */
#include <stddef.h>

/* (GCC could turn the copy loop into a call to memmove() itself: not here) */
__attribute__((optimize("no-tree-loop-distribute-patterns"))) void *memmove(void *dst, const void *src, size_t n)
{
    char *d = dst;
    const char *s = src;
    if (d < s)
        while (n--)
            *d++ = *s++; /* front to back */
    else
        while (n--)
            d[n] = s[n]; /* back to front */
    return dst;
}
