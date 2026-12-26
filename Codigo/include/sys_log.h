#ifndef __SYS_LOG_H__
#define __SYS_LOG_H__

#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>
#include <driver/gpio.h>

typedef enum {
    LOG_LVL_SUCCESS = 0,
    LOG_LVL_WARNING = 1,
    LOG_LVL_ERROR   = 2
} log_level_t;

typedef enum {
    LOG_SUC_SYS_INIT      = 0x01,
    LOG_SUC_SENSORS_OK    = 0x02,
    LOG_SUC_RECOVERED     = 0x03,

    LOG_WRN_REPLACE_SENS  = 0x10,
    LOG_WRN_TEMP_HIGH     = 0x11,
    LOG_WRN_BUF_FULL      = 0x12,

    LOG_ERR_DEVIATION_MAX = 0x20,
    LOG_ERR_OPEN_CIRCUIT  = 0x21,
    LOG_ERR_CRITICAL_STOP = 0x22
} log_code_t;

typedef struct __attribute__((packed)) {
    uint8_t  level;
    uint8_t  code;
    uint16_t extra_val;
    uint32_t timestamp;
} log_entry_t;

typedef void (*sys_log_cb_t)(log_entry_t entry);

esp_err_t sys_log_init(gpio_num_t warn_led, gpio_num_t err_led);
void sys_log_register_cb(sys_log_cb_t cb);
esp_err_t sys_log_trigger(log_level_t level, log_code_t code, uint16_t extra_val);
const char* sys_log_get_level_str(log_level_t level);
const char* sys_log_get_long_msg(log_code_t code);
esp_err_t sys_log_read_flash_history(log_entry_t *out_buffer, size_t max_entries, size_t *out_count);
esp_err_t sys_log_clear_flash(void);

#endif