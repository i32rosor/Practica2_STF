/******************************************************************************
* FILENAME : config.h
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

#ifndef __CONFIG_H__
#define __CONFIG_H__

// freertos
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>

// esp
#include <hal/adc_types.h>
#include <driver/gpio.h>

// propias
#include "system.h"

// Abstracciones para facilitar la legibilidad
#define CORE0 0
#define CORE1 1

// Nombre y estados de la máquina (Conserva Parte 1, Parte 2 y Parte 3)
#define SYS_NAME "STF P1 System"
enum{
	INIT,
    SENSOR_LOOP,
    // Estados Parte 2 (Duplex)
    NORMAL_MODE,
    DEGRADED_MODE,
    ERROR,
    // Estados Parte 3 (TMR)
    WARNING_MODE,
    CRITICAL_ERROR
};

// Configuración de los termistores
#define THERMISTOR_ADC_UNIT ADC_UNIT_1

// Termistor 1 (Principal - Parte 1/2/3)
#define THERMISTOR_ADC_CHANNEL ADC_CHANNEL_6 // GPIO34
#define THERMISTOR_POWER_PIN   GPIO_NUM_25   

// Termistor 2 (Réplica - Parte 2/3)
#define THERMISTOR_2_ADC_CHANNEL ADC_CHANNEL_7 // GPIO35
#define THERMISTOR_2_POWER_PIN   GPIO_NUM_26   

// Termistor 3 (Tercer sensor TMR - Parte 3)
#define THERMISTOR_3_ADC_CHANNEL ADC_CHANNEL_4 // GPIO32
#define THERMISTOR_3_POWER_PIN   GPIO_NUM_33   

//#define SERIES_RESISTANCE 10000       // 10K ohms
//#define NOMINAL_RESISTANCE 10000      // 10K ohms
//#define NOMINAL_TEMPERATURE 298.15    // 25°C en Kelvin
//#define BETA_COEFFICIENT 3950         // Constante B (ajustar según el termistor)

// Configuración del buffer cíclico
#define BUFFER_SIZE  2048
#define BUFFER_TYPE  RINGBUF_TYPE_NOSPLIT

// Estructuras de datos para los ítems de los RingBuffers (Parte 2 + Parte 3)
typedef enum {
    SRC_SENSOR,
    SRC_CHECKER,
    SRC_VOTER
} msg_source_t;

// Ítem que recibe la tarea Monitor (compatible con Parte 2 y Parte 3)
typedef struct {
    msg_source_t source; // Parte 2: fuente del mensaje
    float value;         // Parte 2: valor en float
    uint16_t r_raw;      // Parte 3: valor binario crudo resultante de la votación TMR
} monitor_item_t;

// Ítem que envía la tarea Sensor a la tarea Comprobador (Parte 2)
typedef struct {
    float t1;
    float t2;
} checker_item_t;

// Ítem que envía la tarea Sensor a la tarea Votador en binario crudo (Parte 3)
typedef struct {
    uint16_t t1_raw;
    uint16_t t2_raw;
    uint16_t t3_raw;
} voter_item_t;

// Configuración de las tareas

// SENSOR
SYSTEM_TASK(TASK_SENSOR);
typedef struct 
{
	RingbufHandle_t* rbuf;         // puntero al buffer del Monitor (Parte 1 y 2)
	uint8_t freq;                  // frecuencia de muestreo
    RingbufHandle_t* rbuf_checker; // puntero al buffer del Comprobador (Parte 2)
    uint8_t check_periods;         // número de periodos N (Parte 2)
    RingbufHandle_t* rbuf_voter;   // puntero al buffer del Votador (Parte 3)
} task_sensor_args_t;
#define TASK_SENSOR_TIMEOUT_MS 2000 
#define TASK_SENSOR_STACK_SIZE 4096


// COMPROBADOR (Conservado de Parte 2 para que task_checker.c compile sin errores)
SYSTEM_TASK(TASK_CHECKER);
typedef struct
{
    RingbufHandle_t* rbuf_checker;
    RingbufHandle_t* rbuf_monitor;
} task_checker_args_t;
#define TASK_CHECKER_TIMEOUT_MS 2000
#define TASK_CHECKER_STACK_SIZE 4096


// VOTADOR (Parte 3 - TMR)
SYSTEM_TASK(TASK_VOTER);
typedef struct
{
    RingbufHandle_t* rbuf_in;      // Recibe de Sensor
    RingbufHandle_t* rbuf_out;     // Envía a Monitor
    uint16_t bitmask;              // Máscara binaria para ignorar bits LSB
    uint8_t check_periods;         // N periodos para comprobación de discrepancias
} task_voter_args_t;
#define TASK_VOTER_TIMEOUT_MS 2000
#define TASK_VOTER_STACK_SIZE 4096


// MONITOR
SYSTEM_TASK(TASK_MONITOR);
typedef struct 
{
	RingbufHandle_t* rbuf; // puntero al buffer 
} task_monitor_args_t;
#define TASK_MONITOR_TIMEOUT_MS 2000 
#define TASK_MONITOR_STACK_SIZE 4096

#endif