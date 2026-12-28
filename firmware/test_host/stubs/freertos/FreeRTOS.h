#pragma once
#include <stdint.h>
#include <stddef.h>
typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef void *TaskHandle_t;
typedef void *SemaphoreHandle_t;
typedef void *QueueHandle_t;
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(ms) (ms)
#define pdPASS 1
#define pdTRUE 1
#define taskENTER_CRITICAL(m) ((void)(m))
#define taskEXIT_CRITICAL(m)  ((void)(m))
extern int stub_mutex_depth;               // muss nach jedem Aufruf 0 sein
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (void *)1; }
static inline int xSemaphoreTake(SemaphoreHandle_t m, TickType_t t) { (void)m; (void)t; stub_mutex_depth++; return pdTRUE; }
static inline int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; stub_mutex_depth--; return pdTRUE; }
static inline int xTaskCreate(void (*fn)(void *), const char *n, uint32_t st, void *a, int p, TaskHandle_t *h) { (void)fn; (void)n; (void)st; (void)a; (void)p; (void)h; return pdPASS; }
#define vTaskDelete(h) ((void)(h))
#define vTaskDelay(t)  ((void)(t))
