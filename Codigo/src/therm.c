/**********************************************************************
* FILENAME : therm.c       
*
* DESCRIPTION : Implementación del módulo para encapsular la configuración,
*               alimentación por GPIO y lectura de un termistor NTC.
******************************************************************************/

#include <math.h>
#include <esp_err.h>
#include "therm.h"

/* --- COMENTADO (Versión de la Parte 1 sin control de alimentación GPIO) ---
esp_err_t therm_config(therm_t* thermistor, adc_oneshot_unit_handle_t adc, adc_channel_t channel)
{
    thermistor->adc_hdlr = adc;
    thermistor->adc_channel = channel;

    adc_oneshot_chan_cfg_t channel_cfg = {
        // .atten = ADC_ATTEN_DB_11,
        .atten = ADC_ATTEN_DB_12,    // Rango de 0 a 3.3V
        .bitwidth = ADC_BITWIDTH_12, // Resolución de 12 bits
    };

    return adc_oneshot_config_channel(thermistor->adc_hdlr, thermistor->adc_channel, &channel_cfg);
}
-------------------------------------------------------------------------- */

/**
 * @brief Configura una instancia del termistor (canal ADC y pin GPIO de encendido/apagado).
 */
esp_err_t therm_config(therm_t* thermistor, adc_oneshot_unit_handle_t adc, adc_channel_t channel, gpio_num_t power_pin)
{
    thermistor->adc_hdlr = adc;
    thermistor->adc_channel = channel;
    thermistor->power_pin = power_pin;

    // Configuración del pin GPIO como salida e inicialmente apagado (0)
    gpio_reset_pin(thermistor->power_pin);
    ESP_ERROR_CHECK(gpio_set_direction(thermistor->power_pin, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(thermistor->power_pin, 0));

    // Configuración del canal de la unidad ADC
    adc_oneshot_chan_cfg_t channel_cfg = {
        // .atten = ADC_ATTEN_DB_11,
        .atten = ADC_ATTEN_DB_12,    // Rango de 0 a 3.3V
        .bitwidth = ADC_BITWIDTH_12, // Resolución de 12 bits
    };

    return adc_oneshot_config_channel(thermistor->adc_hdlr, thermistor->adc_channel, &channel_cfg);
}

/**
 * @brief Enciende el termistor poniendo su pin GPIO de alimentación a 1 (3.3V).
 */
esp_err_t therm_on(therm_t thermistor)
{
    return gpio_set_level(thermistor.power_pin, 1);
}

/**
 * @brief Apaga el termistor poniendo su pin GPIO de alimentación a 0 (0V).
 */
esp_err_t therm_off(therm_t thermistor)
{
    return gpio_set_level(thermistor.power_pin, 0);
}

/**
 * @brief Realiza la lectura binaria cruda (LSB) del canal del ADC asociado al termistor.
 */
uint16_t therm_read_lsb(therm_t thermistor)
{
    int raw_value = 0;
    ESP_ERROR_CHECK(adc_oneshot_read(thermistor.adc_hdlr, thermistor.adc_channel, &raw_value));
    return (uint16_t)raw_value;
}

/**
 * @brief Convierte un valor digital crudo (LSB) en voltaje (V).
 */
float _therm_lsb2v(uint16_t lsb)
{
    return (float)((lsb) * 3.3f / 4095.0f);
}

/**
 * @brief Convierte un valor de voltaje (V) a temperatura en grados centígrados (°C).
 */
float _therm_v2t(float v)
{
    float r_ntc = SERIES_RESISTANCE * (3.3f - v) / v;
    float t_kelvin = 1.0f / (1.0f / NOMINAL_TEMPERATURE + (1.0f / BETA_COEFFICIENT) * log(r_ntc / NOMINAL_RESISTANCE));
    return (t_kelvin - 273.15f);
}

/**
 * @brief Lee el termistor y devuelve el voltaje actual (V).
 */
float therm_read_v(therm_t thermistor)
{
    uint16_t lsb = therm_read_lsb(thermistor);
    return _therm_lsb2v(lsb);
}

/**
 * @brief Lee el termistor y devuelve la temperatura actual en grados centígrados (°C).
 */
float therm_read_t(therm_t thermistor)
{
    float v = therm_read_v(thermistor);
    return _therm_v2t(v);
}