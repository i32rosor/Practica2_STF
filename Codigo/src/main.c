/******************************************************************************
* FILENAME : main.c
*
* DESCRIPTION : 
*
* PUBLIC LICENSE :
* Este código es de uso público y libre de modificar bajo los términos de la
* Licencia Pública General GNU (GPL v3) o posterior. Se proporciona "tal cual",
* sin garantías de ningún tipo.
*
* AUTHOR :   Dr. Fernando Leon (fernando.leon@uco.es) University of Cordoba
******************************************************************************/

// libc
#include <stdio.h>
#include <assert.h>

// freertos
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/ringbuf.h>
#include <freertos/semphr.h>

// esp-idf
#include <esp_log.h>
#include <esp_event.h>
#include <nvs_flash.h>

// propias
#include "config.h"
#include "system.h"

static const char *TAG = "STF_P1:main";

void app_main(void)
{
	system_t sys_stf_p1;
	ESP_LOGI(TAG,"Starting STF_P1 system");
	system_create(&sys_stf_p1, SYS_NAME);
	system_register_state(&sys_stf_p1, INIT);
	system_register_state(&sys_stf_p1, SENSOR_LOOP);
	system_register_state(&sys_stf_p1, NORMAL_MODE);
	system_register_state(&sys_stf_p1, DEGRADED_MODE);
	system_register_state(&sys_stf_p1, ERROR);
	// AÑADIDO (Parte 3): Estados del sistema TMR
	system_register_state(&sys_stf_p1, WARNING_MODE);
	system_register_state(&sys_stf_p1, CRITICAL_ERROR);
	system_set_default_state(&sys_stf_p1, INIT);

	// Manejadores de tareas
	system_task_t task_sensor;
	system_task_t task_monitor;
	// system_task_t task_checker; // <-- COMENTADO (Parte 2)
	system_task_t task_voter;      // <-- AÑADIDO (Parte 3)

	// Buffers cíclicos
	RingbufHandle_t rbuf;
	rbuf = xRingbufferCreate(BUFFER_SIZE, BUFFER_TYPE);

	// RingbufHandle_t rbuf_checker = xRingbufferCreate(BUFFER_SIZE, BUFFER_TYPE); // <-- COMENTADO (Parte 2)
	RingbufHandle_t rbuf_voter;
	rbuf_voter = xRingbufferCreate(BUFFER_SIZE, BUFFER_TYPE);

	// Argumentos de las tareas para Parte 3 (TMR)
	// Nota: Una máscara 0xFE00 ignora los 9 bits menos significativos (512 cuentas de margen ~ 2-3 °C de tolerancia)
	// Puedes ajustar .bitmask (ej. 0xFF00, 0xFE00 o 0xFC00) según la sensibilidad que desees en las pruebas.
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
		.bitmask = 0xFFC0,
		.check_periods = 5
	};
	task_monitor_args_t task_monitor_args = {
		.rbuf = &rbuf
	};

	esp_err_t ret;

	STATE_MACHINE(sys_stf_p1) 
	{
		STATE_MACHINE_BEGIN();
		STATE(INIT)
		{
			STATE_BEGIN();
			ESP_LOGI(TAG, "State: INIT");

            ret = nvs_flash_init();
            if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) 
            {
                ESP_ERROR_CHECK(nvs_flash_erase());
                ESP_ERROR_CHECK(nvs_flash_init());
            }

            ESP_LOGI(TAG, "starting sensor task...");
			system_task_start_in_core(&sys_stf_p1, &task_sensor, TASK_SENSOR, "TASK_SENSOR", TASK_SENSOR_STACK_SIZE, &task_sensor_args, 0, CORE0);
			ESP_LOGI(TAG, "Done");

			/* --- COMENTADO (Parte 2: Tarea Comprobador) ---
			ESP_LOGI(TAG, "starting checker task...");
			system_task_start_in_core(&sys_stf_p1, &task_checker, TASK_CHECKER, "TASK_CHECKER", TASK_CHECKER_STACK_SIZE, &task_checker_args, 0, CORE0);
			ESP_LOGI(TAG, "Done");
			---------------------------------------------- */

			// AÑADIDO (Parte 3): Crea la tarea Votador
			ESP_LOGI(TAG, "starting voter task...");
			system_task_start_in_core(&sys_stf_p1, &task_voter, TASK_VOTER, "TASK_VOTER", TASK_VOTER_STACK_SIZE, &task_voter_args, 0, CORE0);
			ESP_LOGI(TAG, "Done");

			vTaskDelay(pdMS_TO_TICKS(1000));

			ESP_LOGI(TAG, "starting monitor task...");
			system_task_start_in_core(&sys_stf_p1, &task_monitor, TASK_MONITOR, "TASK_MONITOR", TASK_MONITOR_STACK_SIZE, &task_monitor_args, 0, CORE1);
			ESP_LOGI(TAG, "Done");

			SWITCH_ST(&sys_stf_p1, NORMAL_MODE);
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
			// Detención controlada de las tareas Sensor y Votador ante discrepancia en los 3 sensores
			system_task_stop(&sys_stf_p1, &task_sensor, TASK_SENSOR_TIMEOUT_MS);
			system_task_stop(&sys_stf_p1, &task_voter, TASK_VOTER_TIMEOUT_MS);
			STATE_END();
		}
		STATE_MACHINE_END();
	}
}