#include "sys_log.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <nvs_flash.h>
#include <nvs.h>

#define NVS_NAMESPACE  "sys_logs"
#define MAX_FLASH_LOGS 32

static sys_log_cb_t s_callback = NULL;
static uint8_t s_write_idx = 0;
static SemaphoreHandle_t s_log_mutex = NULL;
static gpio_num_t s_warn_led = GPIO_NUM_NC;
static gpio_num_t s_err_led = GPIO_NUM_NC;

static void _init_rtc_from_pc_compile_time(void)
{
    if (time(NULL) > 1700000000) return;

    const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char month_str[4] = {0};
    int day = 0, year = 0, hour = 0, min = 0, sec = 0;

    sscanf(__DATE__, "%3s %d %d", month_str, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &min, &sec);

    const char *m_ptr = strstr(months, month_str);
    int month = (m_ptr != NULL) ? (int)((m_ptr - months) / 3) : 0;

    struct tm tm_info = {
        .tm_year = year - 1900,
        .tm_mon  = month,
        .tm_mday = day,
        .tm_hour = hour,
        .tm_min  = min,
        .tm_sec  = sec
    };

    struct timeval tv = {
        .tv_sec  = mktime(&tm_info),
        .tv_usec = 0
    };
    settimeofday(&tv, NULL);
}

static void _update_leds(log_level_t level)
{
    if (s_warn_led != GPIO_NUM_NC)
    {
        gpio_set_level(s_warn_led, (level == LOG_LVL_WARNING) ? 1 : 0);
    }
    if (s_err_led != GPIO_NUM_NC)
    {
        gpio_set_level(s_err_led, (level == LOG_LVL_ERROR) ? 1 : 0);
    }
}

esp_err_t sys_log_init(gpio_num_t warn_led, gpio_num_t err_led)
{
    _init_rtc_from_pc_compile_time();

    s_warn_led = warn_led;
    s_err_led = err_led;

    if (s_warn_led != GPIO_NUM_NC)
    {
        gpio_reset_pin(s_warn_led);
        gpio_set_direction(s_warn_led, GPIO_MODE_OUTPUT);
        gpio_set_level(s_warn_led, 0);
    }
    if (s_err_led != GPIO_NUM_NC)
    {
        gpio_reset_pin(s_err_led);
        gpio_set_direction(s_err_led, GPIO_MODE_OUTPUT);
        gpio_set_level(s_err_led, 0);
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    if (s_log_mutex == NULL)
    {
        s_log_mutex = xSemaphoreCreateMutex();
    }

    nvs_handle_t hdl;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &hdl) == ESP_OK)
    {
        nvs_get_u8(hdl, "idx", &s_write_idx);
        nvs_close(hdl);
    }
    return ESP_OK;
}

void sys_log_register_cb(sys_log_cb_t cb)
{
    s_callback = cb;
}

static esp_err_t _save_to_flash(log_entry_t entry)
{
    nvs_handle_t hdl;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &hdl);
    if (err != ESP_OK) return err;

    char key[8];
    snprintf(key, sizeof(key), "L%02u", s_write_idx);

    err = nvs_set_blob(hdl, key, &entry, sizeof(log_entry_t));
    if (err == ESP_OK)
    {
        s_write_idx = (s_write_idx + 1) % MAX_FLASH_LOGS;
        nvs_set_u8(hdl, "idx", s_write_idx);
        err = nvs_commit(hdl);
    }
    nvs_close(hdl);
    return err;
}

esp_err_t sys_log_trigger(log_level_t level, log_code_t code, uint16_t extra_val)
{
    log_entry_t entry = {
        .level     = (uint8_t)level,
        .code      = (uint8_t)code,
        .extra_val = extra_val,
        .timestamp = (uint32_t)time(NULL)
    };

    _update_leds(level);

    esp_err_t err = ESP_OK;

    if (s_log_mutex != NULL && xSemaphoreTake(s_log_mutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        err = _save_to_flash(entry);
        xSemaphoreGive(s_log_mutex);
    }

    if (s_callback != NULL)
    {
        s_callback(entry);
    }
    return err;
}

const char* sys_log_get_level_str(log_level_t level)
{
    switch (level)
    {
        case LOG_LVL_SUCCESS: return "SUCCESS";
        case LOG_LVL_WARNING: return "WARNING";
        case LOG_LVL_ERROR:   return "ERROR";
        default:              return "UNKNOWN";
    }
}

const char* sys_log_get_long_msg(log_code_t code)
{
    switch (code)
    {
        case LOG_SUC_SYS_INIT:      return "Sistema inicializado correctamente y tareas TMR activas.";
        case LOG_SUC_SENSORS_OK:    return "Comprobacion TMR superada: los 3 termistores coinciden.";
        case LOG_SUC_RECOVERED:     return "Recuperacion completada: el sistema vuelve a NORMAL_MODE.";

        case LOG_WRN_REPLACE_SENS:  return "Discrepancia en un termistor (Val indica ID). Se recomienda sustitucion.";
        case LOG_WRN_TEMP_HIGH:     return "Temperatura fuera del rango habitual (>35 C o <5 C).";
        case LOG_WRN_BUF_FULL:      return "RingBuffer lleno: posible retraso en el procesamiento de datos.";

        case LOG_ERR_DEVIATION_MAX: return "Discrepancia significativa entre los 3 termistores. Lectura no confiable.";
        case LOG_ERR_OPEN_CIRCUIT:  return "Circuito abierto o cable desconectado en un termistor (Val indica ID).";
        case LOG_ERR_CRITICAL_STOP: return "Fallo critico irrecuperable. Deteniendo tareas del sistema.";

        default:                    return "Codigo de log desconocido.";
    }
}

esp_err_t sys_log_read_flash_history(log_entry_t *out_buffer, size_t max_entries, size_t *out_count)
{
    *out_count = 0;
    if (s_log_mutex == NULL || xSemaphoreTake(s_log_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return ESP_ERR_TIMEOUT;
    }

    nvs_handle_t hdl;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &hdl);
    if (err == ESP_OK)
    {
        for (uint8_t i = 0; i < MAX_FLASH_LOGS && *out_count < max_entries; i++)
        {
            char key[8];
            snprintf(key, sizeof(key), "L%02u", i);
            size_t len = sizeof(log_entry_t);
            if (nvs_get_blob(hdl, key, &out_buffer[*out_count], &len) == ESP_OK)
            {
                (*out_count)++;
            }
        }
        nvs_close(hdl);
    }

    xSemaphoreGive(s_log_mutex);
    return err;
}

esp_err_t sys_log_clear_flash(void)
{
    if (s_log_mutex == NULL || xSemaphoreTake(s_log_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return ESP_ERR_TIMEOUT;
    }

    nvs_handle_t hdl;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &hdl);
    if (err == ESP_OK)
    {
        err = nvs_erase_all(hdl);
        s_write_idx = 0;
        nvs_commit(hdl);
        nvs_close(hdl);
    }

    xSemaphoreGive(s_log_mutex);
    return err;
}