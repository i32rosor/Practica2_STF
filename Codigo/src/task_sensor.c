#include <time.h>
#include <stdio.h>
#include <math.h>
#include <sys/time.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_adc/adc_oneshot.h>

#include "config.h"
#include "therm.h"
#include "sys_log.h"

static const char *TAG = "STF_P1:task_sensor";

static SemaphoreHandle_t semSample = NULL;
static void tmrSampleCallback(void* arg)
{
    xSemaphoreGive(semSample);
}

adc_oneshot_unit_handle_t adc_hdlr;

SYSTEM_TASK(TASK_SENSOR)
{
    TASK_BEGIN();
    ESP_LOGI(TAG, "Task Sensor running");

    task_sensor_args_t* ptr_args = (task_sensor_args_t*) TASK_ARGS;
    RingbufHandle_t* rbuf_voter = ptr_args->rbuf_voter;
    uint8_t frequency = ptr_args->freq;
    uint64_t period_us = 1000000 / frequency;

    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = THERMISTOR_ADC_UNIT,
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc_hdlr));

    therm_t t1, t2, t3;
    ESP_ERROR_CHECK(therm_config(&t1, adc_hdlr, THERMISTOR_ADC_CHANNEL, THERMISTOR_POWER_PIN));
    ESP_ERROR_CHECK(therm_config(&t2, adc_hdlr, THERMISTOR_2_ADC_CHANNEL, THERMISTOR_2_POWER_PIN));
    ESP_ERROR_CHECK(therm_config(&t3, adc_hdlr, THERMISTOR_3_ADC_CHANNEL, THERMISTOR_3_POWER_PIN));

    semSample = xSemaphoreCreateBinary();

    const esp_timer_create_args_t tmrSampleArgs = {
        .callback = &tmrSampleCallback,
        .name = "Timer Configuration"
    };

    esp_timer_handle_t tmrSample;
    ESP_ERROR_CHECK(esp_timer_create(&tmrSampleArgs, &tmrSample));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tmrSample, period_us));

    void *ptr;

    TASK_LOOP()
    {
        if (xSemaphoreTake(semSample, ((1000 / frequency) * 1.2) / portTICK_PERIOD_MS))
        {
            therm_on(t1);
            therm_on(t2);
            therm_on(t3);

            uint16_t raw1 = therm_read_lsb(t1);
            uint16_t raw2 = therm_read_lsb(t2);
            uint16_t raw3 = therm_read_lsb(t3);

            therm_off(t1);
            therm_off(t2);
            therm_off(t3);

            if (raw1 == 0 || raw1 >= 4095)
            {
                sys_log_trigger(LOG_LVL_ERROR, LOG_ERR_OPEN_CIRCUIT, 1);
                SWITCH_ST_FROM_TASK(CRITICAL_ERROR);
                continue;
            }
            if (raw2 == 0 || raw2 >= 4095)
            {
                sys_log_trigger(LOG_LVL_ERROR, LOG_ERR_OPEN_CIRCUIT, 2);
                SWITCH_ST_FROM_TASK(CRITICAL_ERROR);
                continue;
            }
            if (raw3 == 0 || raw3 >= 4095)
            {
                sys_log_trigger(LOG_LVL_ERROR, LOG_ERR_OPEN_CIRCUIT, 3);
                SWITCH_ST_FROM_TASK(CRITICAL_ERROR);
                continue;
            }

            voter_item_t item = {
                .t1_raw = raw1,
                .t2_raw = raw2,
                .t3_raw = raw3
            };

            if (xRingbufferSendAcquire(*rbuf_voter, &ptr, sizeof(voter_item_t), pdMS_TO_TICKS(100)) != pdTRUE)
            {
                sys_log_trigger(LOG_LVL_WARNING, LOG_WRN_BUF_FULL, 1);
            }
            else
            {
                memcpy(ptr, &item, sizeof(voter_item_t));
                xRingbufferSendComplete(*rbuf_voter, ptr);
            }
        }
        else
        {
            ESP_LOGI(TAG, "Watchdog (soft) failed");
            esp_restart();
        }
    }

    ESP_LOGI(TAG, "Deteniendo la tarea...");
    ESP_ERROR_CHECK(esp_timer_stop(tmrSample));
    ESP_ERROR_CHECK(esp_timer_delete(tmrSample));
    ESP_ERROR_CHECK(adc_oneshot_del_unit(adc_hdlr));
    TASK_END();
}