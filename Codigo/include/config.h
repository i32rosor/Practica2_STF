#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>

#include <hal/adc_types.h>
#include <driver/gpio.h>

#include "system.h"
#include "sys_log.h"

#define CORE0 0
#define CORE1 1

#define SYS_NAME "STF P1 System"
enum {
    INIT,
    SENSOR_LOOP,
    NORMAL_MODE,
    DEGRADED_MODE,
    ERROR,
    WARNING_MODE,
    CRITICAL_ERROR
};

#define THERMISTOR_ADC_UNIT      ADC_UNIT_1

#define THERMISTOR_ADC_CHANNEL   ADC_CHANNEL_6
#define THERMISTOR_POWER_PIN     GPIO_NUM_25

#define THERMISTOR_2_ADC_CHANNEL ADC_CHANNEL_7
#define THERMISTOR_2_POWER_PIN   GPIO_NUM_26

#define THERMISTOR_3_ADC_CHANNEL ADC_CHANNEL_4
#define THERMISTOR_3_POWER_PIN   GPIO_NUM_33

#define LED_WARNING_PIN          GPIO_NUM_18
#define LED_ERROR_PIN            GPIO_NUM_19

#define BUFFER_SIZE  2048
#define BUFFER_TYPE  RINGBUF_TYPE_NOSPLIT

typedef enum {
    SRC_SENSOR,
    SRC_CHECKER,
    SRC_VOTER,
    SRC_LOG
} msg_source_t;

typedef struct {
    msg_source_t source;
    float value;
    uint16_t r_raw;
    log_entry_t log_entry;
} monitor_item_t;

typedef struct {
    float t1;
    float t2;
} checker_item_t;

typedef struct {
    uint16_t t1_raw;
    uint16_t t2_raw;
    uint16_t t3_raw;
} voter_item_t;

SYSTEM_TASK(TASK_SENSOR);
typedef struct {
    RingbufHandle_t* rbuf;
    uint8_t freq;
    RingbufHandle_t* rbuf_checker;
    uint8_t check_periods;
    RingbufHandle_t* rbuf_voter;
} task_sensor_args_t;
#define TASK_SENSOR_TIMEOUT_MS 2000
#define TASK_SENSOR_STACK_SIZE 4096

SYSTEM_TASK(TASK_VOTER);
typedef struct {
    RingbufHandle_t* rbuf_in;
    RingbufHandle_t* rbuf_out;
    uint16_t bitmask;
    uint8_t check_periods;
} task_voter_args_t;
#define TASK_VOTER_TIMEOUT_MS 2000
#define TASK_VOTER_STACK_SIZE 4096

SYSTEM_TASK(TASK_MONITOR);
typedef struct {
    RingbufHandle_t* rbuf;
} task_monitor_args_t;
#define TASK_MONITOR_TIMEOUT_MS 2000
#define TASK_MONITOR_STACK_SIZE 4096

#endif