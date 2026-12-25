#pragma once
// The FreeRTOS calls src/ uses, on top of the PC's own threads.
#include <stdint.h>
typedef struct Queue *QueueHandle_t;
typedef void *TaskHandle_t;
typedef uint32_t TickType_t;
typedef int BaseType_t;
#define portMAX_DELAY 0xFFFFFFFFu
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdMS_TO_TICKS(ms) (ms)
QueueHandle_t xQueueCreate(uint32_t length, uint32_t item_size);
BaseType_t    xQueueSend(QueueHandle_t q, const void *item, TickType_t wait);
BaseType_t    xQueueReceive(QueueHandle_t q, void *item, TickType_t wait);
BaseType_t    xQueueReset(QueueHandle_t q);
uint32_t      uxQueueMessagesWaiting(QueueHandle_t q);
void          vTaskDelay(TickType_t ticks);
BaseType_t    xTaskCreatePinnedToCore(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int priority, TaskHandle_t *out, int core);
inline BaseType_t xTaskCreate(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int priority, TaskHandle_t *out)
{
    return xTaskCreatePinnedToCore(fn, name, stack, arg, priority, out, 0);
}
