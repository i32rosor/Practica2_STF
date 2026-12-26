/**********************************************************************
* FILENAME : task_sensor.c       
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
#include <math.h>
#include <sys/time.h>
#include <string.h>

// freertos
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// espidf
#include <esp_system.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_adc/adc_oneshot.h>

// propias
#include "config.h"
#include "therm.h" 

static const char *TAG = "STF_P1:task_sensor";

static SemaphoreHandle_t semSample = NULL;
static void tmrSampleCallback(void* arg)
{
	xSemaphoreGive(semSample);
}

adc_oneshot_unit_handle_t adc_hdlr; 

// Tarea SENSOR
SYSTEM_TASK(TASK_SENSOR)
{	
	TASK_BEGIN();
	ESP_LOGI(TAG,"Task Sensor running");

	// Recibe los argumentos de configuración de la tarea y los desempaqueta
	task_sensor_args_t* ptr_args = (task_sensor_args_t*) TASK_ARGS;
	// RingbufHandle_t* rbuf = ptr_args->rbuf;                 // <-- COMENTADO (Parte 1 y 2)
	// RingbufHandle_t* rbuf_checker = ptr_args->rbuf_checker; // <-- COMENTADO (Parte 2)
	// uint8_t N = ptr_args->check_periods;                    // <-- COMENTADO (Parte 2)
	RingbufHandle_t* rbuf_voter = ptr_args->rbuf_voter;        // <-- AÑADIDO (Parte 3)
	uint8_t frequency = ptr_args->freq;
	uint64_t period_us = 1000000 / frequency;

	// Estructura de datos para configurar la unidad ADC
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = THERMISTOR_ADC_UNIT,
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc_hdlr));

	// Configuración de los 3 termistores (t1, t2 y t3)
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
	// float v, v2;    // <-- COMENTADO (Parte 2)
	// uint32_t i = 0; // <-- COMENTADO (Parte 2)

	TASK_LOOP()
	{
		if(xSemaphoreTake(semSample, ((1000/frequency)*1.2)/portTICK_PERIOD_MS))
		{	
			/* --- COMENTADO (Lógica Parte 2 - Duplex) ---
			therm_on(t1);
			v = therm_read_t(t1);
			therm_off(t1);
			i++;
			...
			------------------------------------------- */

			// AÑADIDO (Parte 3 - TMR): Enciende los 3 termistores, lee en binario crudo (LSB) y los apaga
			therm_on(t1);
			therm_on(t2);
			therm_on(t3);

			uint16_t raw1 = therm_read_lsb(t1);
			uint16_t raw2 = therm_read_lsb(t2);
			uint16_t raw3 = therm_read_lsb(t3);

			therm_off(t1);
			therm_off(t2);
			therm_off(t3);

			ESP_LOGI(TAG, "LSB medidos -> T1: %u, T2: %u, T3: %u", raw1, raw2, raw3);

			voter_item_t item = {
				.t1_raw = raw1,
				.t2_raw = raw2,
				.t3_raw = raw3
			};

			// Envía las 3 lecturas crudas a la tarea Votador
			if (xRingbufferSendAcquire(*rbuf_voter, &ptr, sizeof(voter_item_t), pdMS_TO_TICKS(100)) != pdTRUE)
			{
				ESP_LOGW(TAG,"Buffer Votador lleno. Espacio disponible: %d", xRingbufferGetCurFreeSize(*rbuf_voter));
			}
			else 
			{
				memcpy(ptr, &item, sizeof(voter_item_t));
				xRingbufferSendComplete(*rbuf_voter, ptr);
			}
		}
		else
		{
			ESP_LOGI(TAG,"Watchdog (soft) failed");
			esp_restart();
		}
	}
	
	ESP_LOGI(TAG,"Deteniendo la tarea...");
	ESP_ERROR_CHECK(esp_timer_stop(tmrSample));
	ESP_ERROR_CHECK(esp_timer_delete(tmrSample));
	ESP_ERROR_CHECK(adc_oneshot_del_unit(adc_hdlr));
	TASK_END();
}