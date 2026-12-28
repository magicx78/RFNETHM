#pragma once
#include <stdio.h>
#define STUB_LOG(...) do { if (0) printf(__VA_ARGS__); } while (0)
#define ESP_LOGE(t, ...) do { (void)(t); STUB_LOG(__VA_ARGS__); } while (0)
#define ESP_LOGW ESP_LOGE
#define ESP_LOGI ESP_LOGE
#define ESP_LOGD ESP_LOGE
