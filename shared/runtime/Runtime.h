#pragma once
#include <Arduino.h>
#include "../encoding/LineCode.h"
#include <atomic>
#include <stdarg.h>
#include <stdio.h>
#ifndef VLC_EXEC
#define VLC_EXEC 2
#endif
#ifndef VLC_HOST
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <driver/timer.h>
#endif

namespace vlc {
static_assert(VLC_EXEC >= 0 && VLC_EXEC <= 2, "未知的排程設定");
constexpr const char* schedule = VLC_EXEC == 2 ? "DUAL" : VLC_EXEC == 1 ? "SINGLE" : "LOOP";
constexpr int fastCore = 1, workerCore = VLC_EXEC == 2 ? 0 : 1;

#if VLC_EXEC
// ESP-IDF 在回呼傳回 true 時負責切換工作。中斷不操作 ADC、序列埠或封包。
static bool IRAM_ATTR wakeTask(void* target) {
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(static_cast<TaskHandle_t>(target), &wake);
    return wake == pdTRUE;
}
#endif

class Runtime {
    HardwareSerial& port;
    const char* side;
    const uint32_t periodUs;
    uint32_t lastUs = 0, lastStats = 0;
    bool haveTime = false;
    // 各欄位只有一個計時任務寫入，監控端只讀取累計值。
    std::atomic<unsigned> intervals{0}, peak{0};
#if VLC_EXEC
    struct Message { char text[192]; };
    QueueHandle_t messages = nullptr;
    SemaphoreHandle_t output = nullptr;
    TaskHandle_t fast = nullptr, worker = nullptr, uart = nullptr;
    std::atomic<bool> ready{false};
    static void uartTask(void* data) {
        Runtime& rt = *static_cast<Runtime*>(data);
        for (;;) rt.writeOne(portMAX_DELAY);
    }
#endif
public:
    std::atomic<unsigned> missed{0}, queueFull{0}, logDrop{0};
    Runtime(HardwareSerial& serial, const char* role, uint32_t interval)
        : port(serial), side(role), periodUs(interval) {}

    // 在實際取樣或輸出時記錄間距。TX 忽略跨封包的等待。
    void observe(uint32_t us, bool first = false) {
        if (haveTime && !first) {
            const uint32_t dt = us - lastUs;
            const unsigned error = dt >= periodUs ? dt - periodUs : periodUs - dt;
            if (error > peak.load()) peak.store(error);
            ++intervals;
        }
        lastUs = us;
        haveTime = true;
    }

    void emit(const char* format, ...) __attribute__((format(printf, 2, 3))) {
        va_list args;
        va_start(args, format);
#if VLC_EXEC
        Message m{};
        const int n = vsnprintf(m.text, sizeof(m.text), format, args);
        if (n < 0 || unsigned(n) >= sizeof(m.text) || xQueueSend(messages, &m, 0) != pdTRUE)
            ++logDrop;
#else
        char text[192];
        vsnprintf(text, sizeof(text), format, args);
        port.printf("%s", text);
#endif
        va_end(args);
    }

#if VLC_EXEC
    bool writeOne(TickType_t wait) {
        Message msg;
        if (xQueueReceive(messages, &msg, wait) != pdTRUE) return false;
        if (xSemaphoreTake(output, portMAX_DELAY) == pdTRUE) {
            port.printf("%s", msg.text);
            xSemaphoreGive(output);
        } else ++logDrop;
        return true;
    }

    void waitReady() {
        while (!ready.load()) vTaskDelay(1);
    }

    unsigned ticks() {
        const uint32_t n = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(periodUs / 1000 + 100));
        if (n == 0) ++missed;
        else if (n > 1) missed += n - 1;
        return n;
    }

    // 先配置佇列與任務，最後啟動本板硬體計時器。建立失敗不放行收發任務。
    const char* start(TaskFunction_t clockFn, const char* clockName,
                      TaskFunction_t workFn, const char* workName) {
        messages = xQueueCreate(16, sizeof(Message));
        if (!messages) return "LOG_QUEUE";
        output = xSemaphoreCreateMutex();
        if (!output) return "UART_MUTEX";
        if (xTaskCreatePinnedToCore(uartTask, "UARTTask", 4096, this, 1, &uart, workerCore) != pdPASS)
            return "UART_TASK";
        if (xTaskCreatePinnedToCore(workFn, workName, 6144, nullptr, 2, &worker, workerCore) != pdPASS)
            return "WORKER_TASK";
        if (xTaskCreatePinnedToCore(clockFn, clockName, 4096, nullptr, 4, &fast, fastCore) != pdPASS)
            return "TIMER_TASK";
        timer_config_t cfg{};
        cfg.divider = 80; // esp32dev APB 80 MHz，計數單位 1 微秒
        cfg.counter_dir = TIMER_COUNT_UP;
        cfg.counter_en = TIMER_PAUSE;
        cfg.alarm_en = TIMER_ALARM_EN;
        cfg.intr_type = TIMER_INTR_LEVEL;
        cfg.auto_reload = TIMER_AUTORELOAD_EN;
        const auto group = TIMER_GROUP_0;
        const auto id = TIMER_0;
        if (timer_init(group, id, &cfg) != ESP_OK ||
            timer_set_counter_value(group, id, 0) != ESP_OK ||
            timer_set_alarm_value(group, id, periodUs) != ESP_OK ||
            timer_enable_intr(group, id) != ESP_OK ||
            timer_isr_callback_add(group, id, wakeTask, fast, 0) != ESP_OK ||
            timer_start(group, id) != ESP_OK) return "HW_TIMER";
        ready.store(true);
        return nullptr;
    }
#endif

    // 低優先序的 Arduino loop 與 UARTTask 以同一把鎖保護完整輸出行。
    void stats(uint32_t now) {
        if (now - lastStats < 5000) return;
        lastStats = now;
#if VLC_EXEC
        const unsigned h1 = uxTaskGetStackHighWaterMark(fast);
        const unsigned h2 = uxTaskGetStackHighWaterMark(worker);
        const unsigned h3 = uxTaskGetStackHighWaterMark(uart);
        if (xSemaphoreTake(output, pdMS_TO_TICKS(50)) != pdTRUE) { ++logDrop; return; }
#else
        const unsigned h1 = uxTaskGetStackHighWaterMark(nullptr), h2 = 0, h3 = 0;
#endif
        port.printf("RTOS=%s side=%s mode=%s t=%lu fast_core=%d worker_core=%d period_us=%lu intervals=%u "
                    "maxerr_us=%u missed=%u qfull=%u logdrop=%u fast_hwm=%u worker_hwm=%u uart_hwm=%u\n",
                    schedule, side, lineName, (unsigned long)now, fastCore, workerCore, (unsigned long)periodUs,
                    intervals.load(), peak.load(), missed.load(), queueFull.load(), logDrop.load(), h1, h2, h3);
#if VLC_EXEC
        xSemaphoreGive(output);
#endif
    }
};
} // namespace vlc
