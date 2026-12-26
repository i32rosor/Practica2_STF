/**********************************************************************
* FILENAME : task_monitor.c       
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
#include <time.h>
#include <stdio.h>
#include <sys/time.h>

// freertos
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// esp
#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>

// propias
#include "config.h"
#include "therm.h" // AÑADIDO (Parte 3): Para calibrar el valor binario a °C con _therm_lsb2v y _therm_v2t

static const char *TAG = "STF_P1:task_monitor";

// Tarea MONITOR
SYSTEM_TASK(TASK_MONITOR)
{
	TASK_BEGIN();
	ESP_LOGI(TAG,"Task Monitor running");

	task_monitor_args_t* ptr_args = (task_monitor_args_t*) TASK_ARGS;
	RingbufHandle_t* rbuf = ptr_args->rbuf; 

	size_t length;
	void *ptr;
	// float v;                 // <-- COMENTADO (Parte 1 y 2)
	// float desviacion = 0.0f; // <-- COMENTADO (Parte 2)
	monitor_item_t item;

	TASK_LOOP()
	{
		ptr = xRingbufferReceive(*rbuf, &length, pdMS_TO_TICKS(1000));

		if (ptr != NULL) 
		{
			item = *((monitor_item_t *) ptr);
			vRingbufferReturnItem(*rbuf, ptr);

			/* --- COMENTADO (Lógica Parte 2) ---
			if (item.source == SRC_CHECKER)
			{
				desviacion = item.value;
			}
			----------------------------------- */

			// AÑADIDO (Parte 3): Calibración del valor binario resultante (LSB) a Voltios y a °C
			float v = _therm_lsb2v(item.r_raw);
			float temp_c = _therm_v2t(v);

			switch(GET_ST_FROM_TASK())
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
	ESP_LOGI(TAG,"Deteniendo la tarea ...");
	TASK_END();
}