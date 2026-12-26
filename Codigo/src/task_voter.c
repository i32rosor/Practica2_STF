/**********************************************************************
* FILENAME : task_voter.c       
*
* DESCRIPTION : Tarea Votador (TMR) que aplica la máscara binaria, realiza
*               la votación mayoritaria bit a bit y comprueba discrepancias
*               cada N periodos.
******************************************************************************/

#include <stdio.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>

#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>

#include "config.h"

static const char *TAG = "STF_P1:task_voter";

SYSTEM_TASK(TASK_VOTER)
{
    TASK_BEGIN();
    ESP_LOGI(TAG, "Task Voter running");

    task_voter_args_t* ptr_args = (task_voter_args_t*) TASK_ARGS;
    RingbufHandle_t* rbuf_in = ptr_args->rbuf_in;
    RingbufHandle_t* rbuf_out = ptr_args->rbuf_out;
    uint16_t mask = ptr_args->bitmask;
    uint8_t N = ptr_args->check_periods;

    size_t length;
    void *ptr;
    void *out_ptr;
    voter_item_t item;
    uint32_t i = 0;

    TASK_LOOP()
    {
        ptr = xRingbufferReceive(*rbuf_in, &length, pdMS_TO_TICKS(1000));

        if (ptr != NULL)
        {
            item = *((voter_item_t*) ptr);
            vRingbufferReturnItem(*rbuf_in, ptr);
            i++;

            // Aplicamos la máscara binaria a los 3 valores para filtrar los N bits menos significativos
            uint16_t A = item.t1_raw & mask;
            uint16_t B = item.t2_raw & mask;
            uint16_t C = item.t3_raw & mask;

            // Votación mayoritaria bit a bit: R = (A ^ B) v (A ^ C) v (B ^ C)
            uint16_t R = (A & B) | (A & C) | (B & C);

            // Envía el resultado binario crudo a la tarea Monitor
            monitor_item_t mon_item = {
                .source = SRC_VOTER,
                .value = 0.0f,
                .r_raw = R
            };

            if (xRingbufferSendAcquire(*rbuf_out, &out_ptr, sizeof(monitor_item_t), pdMS_TO_TICKS(100)) == pdTRUE)
            {
                memcpy(out_ptr, &mon_item, sizeof(monitor_item_t));
                xRingbufferSendComplete(*rbuf_out, out_ptr);
            }

            // Cada N periodos, comprueba las discrepancias entre los sensores enmascarados
            if (N > 0 && (i % N == 0))
            {
                uint8_t current_st = GET_ST_FROM_TASK();

                if (A == B && B == C)
                {
                    // i. Todos los sensores coinciden en los bits significativos de la máscara
                    if (current_st != NORMAL_MODE)
                    {
                        SWITCH_ST_FROM_TASK(NORMAL_MODE);
                    }
                }
                else if (A == B || A == C || B == C)
                {
                    // ii. Dos sensores coinciden y uno discrepa (un sensor debe ser sustituido)
                    if (current_st != WARNING_MODE)
                    {
                        SWITCH_ST_FROM_TASK(WARNING_MODE);
                    }
                }
                else
                {
                    // iii. Discrepancias significativas entre los tres sensores (fallan 2 o más)
                    if (current_st != CRITICAL_ERROR)
                    {
                        SWITCH_ST_FROM_TASK(CRITICAL_ERROR);
                    }
                }
            }
        }
    }

    ESP_LOGI(TAG, "Deteniendo la tarea Votador...");
    TASK_END();
}