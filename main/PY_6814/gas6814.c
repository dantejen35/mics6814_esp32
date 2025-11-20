/*
 * MICS6814 Gas Sensor Driver for ESP32-S3
 * Based on gas.py from EnviroPlus library
 * Uses ADS1015 ADC for voltage reading
 */

#include "gas6814.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include <math.h>

static const char *TAG = "GAS6814";

////////////////////////////////////////////////////////////////////////////////////////////////////
// Low-level ADS1015 I2C functions
////////////////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ads1015_write_reg(uint8_t address, uint8_t reg, uint16_t data) {
    uint8_t buf[2];
    buf[0] = (data >> 8) & 0xFF;  // MSB first
    buf[1] = data & 0xFF;         // LSB
    return I2C_Write(address, reg, buf, 2);
}

esp_err_t ads1015_read_reg(uint8_t address, uint8_t reg, uint16_t *data) {
    uint8_t buf[2];
    esp_err_t ret = I2C_Read(address, reg, buf, 2);
    if (ret == ESP_OK) {
        *data = (buf[0] << 8) | buf[1];  // MSB first
    }
    return ret;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// ADS1015 ADC functions
////////////////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ads1015_init(gas6814_t *gas) {
    ESP_LOGI(TAG, "Initializing ADS1015 at address 0x%02X", gas->i2c_address);
    
    // Test I2C connection
    uint16_t config;
    esp_err_t ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONFIG, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read ADS1015 config register");
        return ret;
    }
    
    ESP_LOGI(TAG, "ADS1015 config register: 0x%04X", config);
    
    // Set default configuration
    ads1015_set_mode(gas, true);  // Single-shot mode
    ads1015_set_programmable_gain(gas, MICS6814_GAIN);
    ads1015_set_sample_rate(gas, 1600);  // Default for ADS1015
    
    return ESP_OK;
}

esp_err_t ads1015_set_mode(gas6814_t *gas, bool single_shot) {
    uint16_t config;
    esp_err_t ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONFIG, &config);
    if (ret != ESP_OK) return ret;
    
    if (single_shot) {
        config |= ADS1015_CONFIG_MODE_SINGLE;
    } else {
        config &= ~ADS1015_CONFIG_MODE_SINGLE;
    }
    
    return ads1015_write_reg(gas->i2c_address, ADS1015_REG_CONFIG, config);
}

esp_err_t ads1015_set_programmable_gain(gas6814_t *gas, float gain) {
    uint16_t config;
    esp_err_t ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONFIG, &config);
    if (ret != ESP_OK) return ret;
    
    // Clear PGA bits
    config &= ~0x0E00;
    
    // Set gain based on value
    if (gain <= 0.256f) {
        config |= ADS1015_CONFIG_PGA_0_256V;
    } else if (gain <= 0.512f) {
        config |= ADS1015_CONFIG_PGA_0_512V;
    } else if (gain <= 1.024f) {
        config |= ADS1015_CONFIG_PGA_1_024V;
    } else if (gain <= 2.048f) {
        config |= ADS1015_CONFIG_PGA_2_048V;
    } else if (gain <= 4.096f) {
        config |= ADS1015_CONFIG_PGA_4_096V;
    } else {
        config |= ADS1015_CONFIG_PGA_6_144V;
    }
    
    gas->adc_gain = gain;
    ESP_LOGI(TAG, "Set ADS1015 gain to %.3f", gain);
    
    return ads1015_write_reg(gas->i2c_address, ADS1015_REG_CONFIG, config);
}

esp_err_t ads1015_set_sample_rate(gas6814_t *gas, uint16_t rate) {
    uint16_t config;
    esp_err_t ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONFIG, &config);
    if (ret != ESP_OK) return ret;
    
    // Clear data rate bits
    config &= ~0x00E0;
    
    // Set sample rate
    if (rate <= 128) {
        config |= ADS1015_CONFIG_DR_128SPS;
    } else if (rate <= 250) {
        config |= ADS1015_CONFIG_DR_250SPS;
    } else if (rate <= 490) {
        config |= ADS1015_CONFIG_DR_490SPS;
    } else if (rate <= 920) {
        config |= ADS1015_CONFIG_DR_920SPS;
    } else if (rate <= 1600) {
        config |= ADS1015_CONFIG_DR_1600SPS;
    } else if (rate <= 2400) {
        config |= ADS1015_CONFIG_DR_2400SPS;
    } else {
        config |= ADS1015_CONFIG_DR_3300SPS;
    }
    
    gas->sample_rate = rate;
    ESP_LOGI(TAG, "Set ADS1015 sample rate to %d SPS", rate);
    
    return ads1015_write_reg(gas->i2c_address, ADS1015_REG_CONFIG, config);
}

float ads1015_get_voltage(gas6814_t *gas, uint8_t channel) {
    uint16_t config;
    esp_err_t ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONFIG, &config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read config for channel %d", channel);
        return -1.0f;
    }
    
    // Clear MUX bits and set channel
    config &= ~0x7000;
    switch (channel) {
        case 0:  // in0/gnd - oxidising
            config |= ADS1015_CONFIG_MUX_SINGLE_0;
            break;
        case 1:  // in1/gnd - reducing
            config |= ADS1015_CONFIG_MUX_SINGLE_1;
            break;
        case 2:  // in2/gnd - nh3
            config |= ADS1015_CONFIG_MUX_SINGLE_2;
            break;
        case 3:  // ref/gnd - reference
            config |= ADS1015_CONFIG_MUX_SINGLE_3;
            break;
        default:
            ESP_LOGE(TAG, "Invalid ADC channel %d", channel);
            return -1.0f;
    }
    
    // Start single conversion
    config |= ADS1015_CONFIG_OS_SINGLE;
    
    ret = ads1015_write_reg(gas->i2c_address, ADS1015_REG_CONFIG, config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to start conversion for channel %d", channel);
        return -1.0f;
    }
    
    // Wait for conversion to complete
    vTaskDelay(pdMS_TO_TICKS(10));
    
    // Read conversion result
    uint16_t result;
    ret = ads1015_read_reg(gas->i2c_address, ADS1015_REG_CONVERSION, &result);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read conversion result for channel %d", channel);
        return -1.0f;
    }
    
    // Convert to voltage (12-bit result, signed)
    int16_t signed_result = (int16_t)result;
    if (signed_result < 0) signed_result = 0;  // Clamp to positive
    
    float voltage = ((float)signed_result / 32768.0f) * gas->adc_gain;
    
    ESP_LOGI(TAG, "Channel %d: Raw=0x%04X (%d), Voltage=%.3fV", 
             channel, result, signed_result, voltage);
    
    return voltage;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Gas sensor functions
////////////////////////////////////////////////////////////////////////////////////////////////////
esp_err_t gas6814_setup(gas6814_t *gas) {
    if (gas->is_setup) {
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Setting up MICS6814 with ADS1015...");
    
    gas->is_setup = true;
    gas->i2c_address = ADS1015_I2C_ADDRESS_ALTERNATE;  // 0x49 like in gas.py
    gas->adc_enabled = false;
    gas->adc_gain = MICS6814_GAIN;
    
    // Initialize ADS1015
    esp_err_t ret = ads1015_init(gas);
    if (ret == ESP_OK) {
        gas->is_available = true;
        ESP_LOGI(TAG, "ADS1015 initialized successfully");
    } else {
        gas->is_available = false;
        ESP_LOGE(TAG, "ADS1015 initialization failed");
        return ret;
    }
    
    // Initialize heater GPIO
    gpio_config_t heater_config = {
        .pin_bit_mask = (1ULL << MICS6814_HEATER_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&heater_config);
    gpio_set_level(MICS6814_HEATER_PIN, 1);  // Turn on heater (HIGH = ON)
    
    ESP_LOGI(TAG, "MICS6814 setup completed");
    return ESP_OK;
}

bool gas6814_available(gas6814_t *gas) {
    gas6814_setup(gas);
    return gas->is_available;
}

esp_err_t gas6814_cleanup(gas6814_t *gas) {
    // Turn off heater
    gpio_set_level(MICS6814_HEATER_PIN, 0);
    ESP_LOGI(TAG, "MICS6814 cleanup completed");
    return ESP_OK;
}

void gas6814_enable_adc(gas6814_t *gas, bool value) {
    gas->adc_enabled = value;
    ESP_LOGI(TAG, "ADC reading %s", value ? "enabled" : "disabled");
}

void gas6814_set_adc_gain(gas6814_t *gas, float value) {
    gas->adc_gain = value;
    ESP_LOGI(TAG, "ADC gain set to %.3f", value);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
mics6814_reading_t gas6814_read_all(gas6814_t *gas) {
    ESP_LOGI(TAG, "Reading all gas sensors...");
    
    mics6814_reading_t reading = {0};
    
    if (!gas6814_available(gas)) {
        ESP_LOGE(TAG, "Gas sensor not available");
        return reading;
    }
    
    // Read voltages from ADS1015 channels
    float ox_voltage = ads1015_get_voltage(gas, 0);   // in0/gnd - oxidising
    float red_voltage = ads1015_get_voltage(gas, 1);  // in1/gnd - reducing
    float nh3_voltage = ads1015_get_voltage(gas, 2);  // in2/gnd - nh3
    
    // Convert voltages to resistance using the same formula as gas.py
    // resistance = (voltage * 56000) / (3.3 - voltage)
    
    // Oxidising gases
    if (3.3f > ox_voltage && ox_voltage > 0.0f) {
        reading.oxidising = (ox_voltage * 56000.0f) / (3.3f - ox_voltage);
    } else {
        reading.oxidising = 0.0f;
    }
    
    // Reducing gases
    if (3.3f > red_voltage && red_voltage > 0.0f) {
        reading.reducing = (red_voltage * 56000.0f) / (3.3f - red_voltage);
    } else {
        reading.reducing = 0.0f;
    }
    
    // NH3/Ammonia
    if (3.3f > nh3_voltage && nh3_voltage > 0.0f) {
        reading.nh3 = (nh3_voltage * 56000.0f) / (3.3f - nh3_voltage);
    } else {
        reading.nh3 = 0.0f;
    }
    
    // Additional ADC reading if enabled
    if (gas->adc_enabled) {
        if (gas->adc_gain == MICS6814_GAIN) {
            reading.adc = ads1015_get_voltage(gas, 3);  // ref/gnd
        } else {
            // Temporarily change gain
            float original_gain = gas->adc_gain;
            ads1015_set_programmable_gain(gas, gas->adc_gain);
            vTaskDelay(pdMS_TO_TICKS(50));  // Wait for gain change
            reading.adc = ads1015_get_voltage(gas, 3);
            ads1015_set_programmable_gain(gas, original_gain);  // Restore original gain
        }
    } else {
        reading.adc = 0.0f;
    }
    
    ESP_LOGI(TAG, "Gas readings: OX=%.1fΩ, RED=%.1fΩ, NH3=%.1fΩ, ADC=%.3fV", 
             reading.oxidising, reading.reducing, reading.nh3, reading.adc);
    
    return reading;
}

float gas6814_read_oxidising(gas6814_t *gas) {
    ESP_LOGI(TAG, "Reading oxidising gases...");
    return gas6814_read_all(gas).oxidising;
}

float gas6814_read_reducing(gas6814_t *gas) {
    ESP_LOGI(TAG, "Reading reducing gases...");
    return gas6814_read_all(gas).reducing;
}

float gas6814_read_nh3(gas6814_t *gas) {
    ESP_LOGI(TAG, "Reading NH3/ammonia...");
    return gas6814_read_all(gas).nh3;
}

float gas6814_read_adc(gas6814_t *gas) {
    ESP_LOGI(TAG, "Reading additional ADC...");
    return gas6814_read_all(gas).adc;
}
