#include <time.h>
#include <stdio.h>
#include <sys/time.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "config.h"
#include "therm.h"
#include "sys_log.h"

static const char *TAG = "STF_P1:task_monitor";

static void print_long_log(const log_entry_t *e, const char *prefix)
{
    const char *lvl = sys_log_get_level_str((log_level_t)e->level);
    const char *msg = sys_log_get_long_msg((log_code_t)e->code);

    time_t raw_time = (time_t)e->timestamp;
    struct tm tm_info;
    char time_str[24];
    localtime_r(&raw_time, &tm_info);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &tm_info);

    if (e->level == LOG_LVL_ERROR)
    {
        ESP_LOGE(TAG, "%s[%s] [%s] (0x%02X | Val:%u): %s",
                 prefix, time_str, lvl, e->code, e->extra_val, msg);
    }
    else if (e->level == LOG_LVL_WARNING)
    {
        ESP_LOGW(TAG, "%s[%s] [%s] (0x%02X | Val:%u): %s",
                 prefix, time_str, lvl, e->code, e->extra_val, msg);
    }
    else
    {
        ESP_LOGI(TAG, "%s[%s] [%s] (0x%02X | Val:%u): %s",
                 prefix, time_str, lvl, e->code, e->extra_val, msg);
    }
}

SYSTEM_TASK(TASK_MONITOR)
{
    TASK_BEGIN();
    ESP_LOGI(TAG, "Task Monitor running");

    task_monitor_args_t* ptr_args = (task_monitor_args_t*) TASK_ARGS;
    RingbufHandle_t* rbuf = ptr_args->rbuf;

    log_entry_t history[32];
    size_t hist_count = 0;
    if (sys_log_read_flash_history(history, 32, &hist_count) == ESP_OK && hist_count > 0)
    {
        ESP_LOGI(TAG, "=== HISTORICO EN FLASH (%u registros) ===", (unsigned int)hist_count);
        for (size_t idx = 0; idx < hist_count; idx++)
        {
            print_long_log(&history[idx], "[FLASH] ");
        }
        ESP_LOGI(TAG, "=========================================");
    }

    size_t length;
    void *ptr;
    monitor_item_t item;

    TASK_LOOP()
    {
        ptr = xRingbufferReceive(*rbuf, &length, pdMS_TO_TICKS(1000));

        if (ptr != NULL)
        {
            item = *((monitor_item_t *) ptr);
            vRingbufferReturnItem(*rbuf, ptr);

            if (item.source == SRC_LOG)
            {
                print_long_log(&item.log_entry, "[LIVE] ");
                if (item.log_entry.code == LOG_ERR_CRITICAL_STOP)
                {
                    ESP_LOGE(TAG, "CRITICAL_ERROR: Discrepancia significativa entre los tres sensores. Deteniendo sistema.");
                    break;
                }
                continue;
            }

            float v = _therm_lsb2v(item.r_raw);
            float temp_c = _therm_v2t(v);

            switch (GET_ST_FROM_TASK())
            {
                case NORMAL_MODE:
                    ESP_LOGI(TAG, "NORMAL_MODE (TMR): T = %.2f °C (LSB: %u)", temp_c, item.r_raw);
                    break;

                case WARNING_MODE:
                    ESP_LOGW(TAG, "WARNING_MODE (TMR): T = %.2f °C [AVISO: Un sensor presenta discrepancias y debe ser sustituido]", temp_c);
                    break;

                case CRITICAL_ERROR:
                    ESP_LOGE(TAG, "CRITICAL_ERROR: Discrepancia significativa entre los tres sensores. Deteniendo sistema.");
                    TASK_END();
                    break;

                default:
                    vTaskDelay(100);
                    break;
            }
        }
        else
        {
            if (GET_ST_FROM_TASK() == CRITICAL_ERROR)
            {
                ESP_LOGE(TAG, "CRITICAL_ERROR: Discrepancia significativa entre los tres sensores. Deteniendo sistema.");
                break;
            }
            ESP_LOGW(TAG, "Esperando datos ...");
        }
    }

    ESP_LOGI(TAG, "Deteniendo la tarea ...");
    TASK_END();
}