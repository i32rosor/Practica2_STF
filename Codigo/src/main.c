#include <stdio.h>
#include <string.h>
#include <assert.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/ringbuf.h>
#include <freertos/semphr.h>

#include <esp_log.h>
#include <esp_event.h>
#include <nvs_flash.h>

#include "config.h"
#include "system.h"
#include "sys_log.h"

static const char *TAG = "STF_P1:main";
static RingbufHandle_t s_rbuf_monitor = NULL;

static void log_to_monitor_cb(log_entry_t entry)
{
    if (s_rbuf_monitor == NULL) return;

    monitor_item_t mon_item = {
        .source = SRC_LOG,
        .value = 0.0f,
        .r_raw = 0,
        .log_entry = entry
    };

    void *ptr = NULL;
    if (xRingbufferSendAcquire(s_rbuf_monitor, &ptr, sizeof(monitor_item_t), pdMS_TO_TICKS(50)) == pdTRUE)
    {
        memcpy(ptr, &mon_item, sizeof(monitor_item_t));
        xRingbufferSendComplete(s_rbuf_monitor, ptr);
    }
}

void app_main(void)
{
    system_t sys_stf_p1;
    ESP_LOGI(TAG, "Starting STF_P1 system");
    system_create(&sys_stf_p1, SYS_NAME);
    system_register_state(&sys_stf_p1, INIT);
    system_register_state(&sys_stf_p1, SENSOR_LOOP);
    system_register_state(&sys_stf_p1, NORMAL_MODE);
    system_register_state(&sys_stf_p1, DEGRADED_MODE);
    system_register_state(&sys_stf_p1, ERROR);
    system_register_state(&sys_stf_p1, WARNING_MODE);
    system_register_state(&sys_stf_p1, CRITICAL_ERROR);
    system_set_default_state(&sys_stf_p1, INIT);

    system_task_t task_sensor;
    system_task_t task_monitor;
    system_task_t task_voter;

    RingbufHandle_t rbuf = xRingbufferCreate(BUFFER_SIZE, BUFFER_TYPE);
    RingbufHandle_t rbuf_voter = xRingbufferCreate(BUFFER_SIZE, BUFFER_TYPE);
    s_rbuf_monitor = rbuf;

    task_sensor_args_t task_sensor_args = {
        .rbuf = &rbuf,
        .freq = 1,
        .rbuf_checker = NULL,
        .check_periods = 5,
        .rbuf_voter = &rbuf_voter
    };
    task_voter_args_t task_voter_args = {
        .rbuf_in = &rbuf_voter,
        .rbuf_out = &rbuf,
        .bitmask = 0xFF00,
        .check_periods = 5
    };
    task_monitor_args_t task_monitor_args = {
        .rbuf = &rbuf
    };


    STATE_MACHINE(sys_stf_p1)
    {
        STATE_MACHINE_BEGIN();
        STATE(INIT)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: INIT");

            ESP_ERROR_CHECK(sys_log_init(LED_WARNING_PIN, LED_ERROR_PIN));
            sys_log_register_cb(log_to_monitor_cb);

            ESP_LOGI(TAG, "starting sensor task...");
            system_task_start_in_core(&sys_stf_p1, &task_sensor, TASK_SENSOR, "TASK_SENSOR", TASK_SENSOR_STACK_SIZE, &task_sensor_args, 0, CORE0);

            ESP_LOGI(TAG, "starting voter task...");
            system_task_start_in_core(&sys_stf_p1, &task_voter, TASK_VOTER, "TASK_VOTER", TASK_VOTER_STACK_SIZE, &task_voter_args, 0, CORE0);

            vTaskDelay(pdMS_TO_TICKS(1000));

            ESP_LOGI(TAG, "starting monitor task...");
            system_task_start_in_core(&sys_stf_p1, &task_monitor, TASK_MONITOR, "TASK_MONITOR", TASK_MONITOR_STACK_SIZE, &task_monitor_args, 0, CORE1);

            SWITCH_ST(&sys_stf_p1, NORMAL_MODE);
            sys_log_trigger(LOG_LVL_SUCCESS, LOG_SUC_SYS_INIT, 0);
            STATE_END();
        }
        STATE(SENSOR_LOOP)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: SENSOR_LOOP");
            STATE_END();
        }
        STATE(NORMAL_MODE)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: NORMAL_MODE");
            STATE_END();
        }
        STATE(DEGRADED_MODE)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: DEGRADED_MODE");
            STATE_END();
        }
        STATE(WARNING_MODE)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: WARNING_MODE");
            STATE_END();
        }
        STATE(ERROR)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: ERROR");
            system_task_stop(&sys_stf_p1, &task_sensor, TASK_SENSOR_TIMEOUT_MS);
            STATE_END();
        }
        STATE(CRITICAL_ERROR)
        {
            STATE_BEGIN();
            ESP_LOGI(TAG, "State: CRITICAL_ERROR");
            sys_log_trigger(LOG_LVL_ERROR, LOG_ERR_CRITICAL_STOP, 0);
            system_task_stop(&sys_stf_p1, &task_sensor, TASK_SENSOR_TIMEOUT_MS);
            system_task_stop(&sys_stf_p1, &task_voter, TASK_VOTER_TIMEOUT_MS);
            STATE_END();
        }
        STATE_MACHINE_END();
    }
}