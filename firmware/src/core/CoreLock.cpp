#ifdef ARDUINO
#include "core/CoreLock.h"
#include <freertos/semphr.h>

static SemaphoreHandle_t s_mutex;
void CoreLock::init() { s_mutex = xSemaphoreCreateRecursiveMutex(); configASSERT(s_mutex); }
CoreLock::CoreLock() { xSemaphoreTakeRecursive(s_mutex, portMAX_DELAY); }
CoreLock::~CoreLock() { xSemaphoreGiveRecursive(s_mutex); }
#endif
