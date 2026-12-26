/**********************************************************************
* FILENAME : task_checker.c       
*
* DESCRIPTION : Tarea Comprobador que recibe las lecturas de T1 y T2,
*               calcula la desviación relativa, la envía al Monitor e
*               induce los cambios de estado en la máquina de estados.
******************************************************************************/

// libc
#include <stdio.h>
#include <math.h>
#include <string.h>

// freertos
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>

// esp
#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>

// propias
#include "config.h"

static const char *TAG = "STF_P1:task_checker";

// Tarea COMPROBADOR
SYSTEM_TASK(TASK_CHECKER)
{
    TASK_BEGIN();
    ESP_LOGI(TAG, "Task Checker running");

    // Recibe y desempaqueta los argumentos de configuración
    task_checker_args_t* ptr_args = (task_checker_args_t*) TASK_ARGS;
    RingbufHandle_t* rbuf_checker = ptr_args->rbuf_checker;
    RingbufHandle_t* rbuf_monitor = ptr_args->rbuf_monitor;

    size_t length;
    void *ptr;
    void *out_ptr;
    checker_item_t item;
    float desv;

    TASK_LOOP()
    {
        // Espera a recibir t1 y t2 desde el RingBuffer del Comprobador
        ptr = xRingbufferReceive(*rbuf_checker, &length, pdMS_TO_TICKS(1000));

        if (ptr != NULL)
        {
            item = *((checker_item_t*) ptr);
            vRingbufferReturnItem(*rbuf_checker, ptr);

            // Calcula la desviación relativa respecto al termistor de referencia (en tanto por uno, ej: 0.12 = 12%)
            desv = fabsf(item.t1 - item.t2) / fabsf(item.t2);
            ESP_LOGI(TAG, "T1: %.2f, T2: %.2f -> Desviacion: %.2f (%.1f%%)", item.t1, item.t2, desv, desv * 100.0f);

            // Envía la desviación a la tarea Monitor
            monitor_item_t mon_item = {
                .source = SRC_CHECKER,
                .value = desv
            };

            if (xRingbufferSendAcquire(*rbuf_monitor, &out_ptr, sizeof(monitor_item_t), pdMS_TO_TICKS(100)) == pdTRUE)
            {
                memcpy(out_ptr, &mon_item, sizeof(monitor_item_t));
                xRingbufferSendComplete(*rbuf_monitor, out_ptr);
            }

            // Induce el cambio de estado según la desviación calculada (Diagrama de estados)
            uint8_t current_st = GET_ST_FROM_TASK();
            if (desv >= 0.20f)
            {
                if (current_st == NORMAL_MODE || current_st == DEGRADED_MODE)
                {
                    SWITCH_ST_FROM_TASK(ERROR);
                }
            }
            else if (desv > 0.10f && desv < 0.20f)
            {
                if (current_st == NORMAL_MODE)
                {
                    SWITCH_ST_FROM_TASK(DEGRADED_MODE);
                }
            }
            else // desv <= 0.10f (10%)
            {
                if (current_st == DEGRADED_MODE)
                {
                    SWITCH_ST_FROM_TASK(NORMAL_MODE);
                }
            }
        }
    }

    ESP_LOGI(TAG, "Deteniendo la tarea Comprobador...");
    TASK_END();
}