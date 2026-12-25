// Memory for LVGL: see include/ui_mem.h for the idea.
#ifdef ESP_PLATFORM
#include "ui_mem.h"
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"

#define INTERNAL_SHARE (24 * 1024)
#define OVERHEAD 16   // what the heap adds to every block

static size_t s_internal;   // bytes of internal memory LVGL has now

void *ui_mem_alloc(size_t n)
{
    void *p = NULL;
    if (__atomic_load_n(&s_internal, __ATOMIC_RELAXED) + n + OVERHEAD <= INTERNAL_SHARE)
        p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_malloc(n, MALLOC_CAP_8BIT);   // no PSRAM left
    if (p && esp_ptr_internal(p)) __atomic_add_fetch(&s_internal, heap_caps_get_allocated_size(p) + OVERHEAD, __ATOMIC_RELAXED);
    return p;
}

void ui_mem_free(void *p)
{
    if (!p) return;
    if (esp_ptr_internal(p)) __atomic_sub_fetch(&s_internal, heap_caps_get_allocated_size(p) + OVERHEAD, __ATOMIC_RELAXED);
    heap_caps_free(p);
}

void *ui_mem_realloc(void *p, size_t n)
{
    if (!p) return ui_mem_alloc(n);
    // Always a new block: "had" is rounded up, so writing up to it could run
    // over the end marker that the heap puts right behind the size asked for.
    size_t had = heap_caps_get_allocated_size(p);
    void *q = ui_mem_alloc(n);
    if (!q) return NULL;                                // p stays valid, like realloc()
    memcpy(q, p, n < had ? n : had);
    ui_mem_free(p);
    return q;
}
#endif
