#pragma once
// Memory for LVGL (set in lv_conf.h). The board has little internal memory, and
// Wi-Fi, linking boards and the speaker can only use that kind. So LVGL gets a
// fixed share of it, enough to keep the game screen quick, and everything above
// that (menus, long lists) goes to the 8 MB PSRAM. See src/hal/ui_mem.c.
#include <stddef.h>
#include <stdlib.h>

#ifdef ESP_PLATFORM
#ifdef __cplusplus
extern "C" {
#endif
void *ui_mem_alloc(size_t n);
void *ui_mem_realloc(void *p, size_t n);
void  ui_mem_free(void *p);
#ifdef __cplusplus
}
#endif
#else   // simulator on a PC
#define ui_mem_alloc   malloc
#define ui_mem_realloc realloc
#define ui_mem_free    free
#endif
