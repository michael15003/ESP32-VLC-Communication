#pragma once
// 決定性測試替身。測試程式逐步推進任務，不模擬真實 CPU 排程與堆疊用量。
#include <cassert>
#include <cstring>
#include <deque>
#include <vector>
#include <memory>

#define IRAM_ATTR
using TickType_t = uint32_t;
using BaseType_t = int;
using TaskFunction_t = void (*)(void*);
constexpr int pdFALSE = 0, pdTRUE = 1, pdPASS = 1, ESP_OK = 0;
constexpr unsigned portMAX_DELAY = 0xffffffff;
inline unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
inline void vTaskDelay(unsigned) {}

struct Task { int core; unsigned pending = 0; };
using TaskHandle_t = Task*;
struct Mailbox {
    unsigned limit, width;
    std::deque<std::vector<uint8_t>> entries;
};
using QueueHandle_t = Mailbox*;
using SemaphoreHandle_t = bool*;
namespace mock {
static std::deque<Task> tasks;
static std::deque<Mailbox> boxes;
static std::deque<bool> locks;
static TaskHandle_t current;
static int failAt = 0;
inline bool failure() { return failAt > 0 && --failAt == 0; }
struct Timer {
    unsigned period;
    bool (*isr)(void*);
    TaskHandle_t handle;
    void fire(unsigned n = 1) {
        current = handle;
        while (n--) assert(isr(handle));
    }
};
static Timer timer;
}
inline unsigned uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
inline int xTaskCreatePinnedToCore(TaskFunction_t, const char*, unsigned, void*, unsigned,
                                   TaskHandle_t* out, int core) {
    if (mock::failure()) return 0;
    mock::tasks.emplace_back();
    *out = &mock::tasks.back();
    (*out)->core = core;
    return pdPASS;
}
inline QueueHandle_t xQueueCreate(unsigned length, unsigned width) {
    if (mock::failure()) return nullptr;
    mock::boxes.push_back({length, width, {}});
    return &mock::boxes.back();
}
inline int xQueueSend(QueueHandle_t q, const void* item, unsigned wait) {
    assert(wait == 0);
    if (q->entries.size() == q->limit) return pdFALSE;
    auto bytes = static_cast<const uint8_t*>(item);
    q->entries.emplace_back(bytes, bytes + q->width);
    return pdTRUE;
}
inline int xQueueReceive(QueueHandle_t q, void* item, unsigned) {
    if (q->entries.empty()) return pdFALSE;
    std::memcpy(item, q->entries.front().data(), q->width);
    q->entries.pop_front();
    return pdTRUE;
}
inline SemaphoreHandle_t xSemaphoreCreateMutex() {
    if (mock::failure()) return nullptr;
    mock::locks.push_back(false);
    return &mock::locks.back();
}
inline int xSemaphoreTake(SemaphoreHandle_t lock, unsigned) {
    assert(!*lock);
    *lock = true;
    return pdTRUE;
}
inline int xSemaphoreGive(SemaphoreHandle_t lock) {
    assert(*lock);
    *lock = false;
    return pdTRUE;
}
inline void vTaskNotifyGiveFromISR(TaskHandle_t t, BaseType_t* woke) {
    ++t->pending;
    *woke = pdTRUE;
}
inline uint32_t ulTaskNotifyTake(BaseType_t clear, unsigned) {
    assert(clear == pdTRUE);
    unsigned count = mock::current->pending;
    mock::current->pending = 0;
    return count;
}
struct timer_config_t {
    int divider, counter_dir, counter_en, alarm_en, intr_type, auto_reload;
};
enum { TIMER_GROUP_0, TIMER_0, TIMER_COUNT_UP, TIMER_PAUSE, TIMER_ALARM_EN,
       TIMER_INTR_LEVEL, TIMER_AUTORELOAD_EN };
inline int timer_init(int, int, timer_config_t* cfg) {
    assert(cfg->divider == 80 && cfg->auto_reload == TIMER_AUTORELOAD_EN);
    return mock::failure() ? -1 : ESP_OK;
}
inline int timer_set_counter_value(int, int, uint64_t) { return ESP_OK; }
inline int timer_set_alarm_value(int, int, uint64_t us) {
    mock::timer.period = unsigned(us);
    return ESP_OK;
}
inline int timer_enable_intr(int, int) { return ESP_OK; }
inline int timer_isr_callback_add(int, int, bool (*fn)(void*), void* target, int) {
    mock::timer.isr = fn;
    mock::timer.handle = static_cast<TaskHandle_t>(target);
    return mock::failure() ? -1 : ESP_OK;
}
inline int timer_start(int, int) { return mock::failure() ? -1 : ESP_OK; }
