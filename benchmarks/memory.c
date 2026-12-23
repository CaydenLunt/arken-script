/* Linked only in the untimed probe. Track requested payload, excluding
 * allocator headers, transient realloc copies and pre-existing inputs. */
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

union header
{
    /* These payloads contain pointers and integers. MSVC's C headers
     * do not always expose max_align_t. */
    void *pointer;
    long double align;
    size_t size;
};
static size_t live, baseline;
size_t peak_bytes, allocation_calls;

void begin_probe(void)
{
    baseline = live;
    peak_bytes = allocation_calls = 0;
}
static void *resize_payload(void *ptr, size_t size)
{
    union header *old = ptr ? (union header *)ptr - 1 : NULL;
    size_t previous = old ? old->size : 0;
    if (size > SIZE_MAX - sizeof(union header))
        return NULL;
    union header *next = realloc(old, sizeof *next + size);
    if (!next)
        return NULL;
    next->size = size;
    live = live - previous + size;
    allocation_calls++;
    if (live > baseline + peak_bytes)
        peak_bytes = live - baseline;
    return next + 1;
}
static void *zero_payload(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return NULL;
    void *ptr = resize_payload(NULL, count * size);
    if (ptr)
        memset(ptr, 0, count * size);
    return ptr;
}
static void release_payload(void *ptr)
{
    if (ptr)
    {
        union header *h = (union header *)ptr - 1;
        live -= h->size;
        free(h);
    }
}
#define realloc resize_payload
#define calloc zero_payload
#define free release_payload
#include "../compiler/frontend/ast/ast.c"
#include "../compiler/frontend/resolver.c"
