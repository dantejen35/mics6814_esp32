/*
 * MICS6814 Gas Sensor Driver for ESP32-S3
 * Based on gas.py from EnviroPlus library
 * Uses ADS1015 ADC for voltage reading
 */

#ifndef _GAS6814_H
#define _GAS6814_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "I2C_Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////
// Constants
////////////////////////////////////////////////////////////////////////////////////////////////////
#define MICS6814_GAIN                   6.144f
#define ADS1015_I2C_ADDRESS_DEFAULT     0x18
#define ADS1015_I2C_ADDRESS_ALTERNATE   0x19

// ADS1015 registers
#define ADS1015_REG_CONVERSION          0x00
#define ADS1015_REG_CONFIG              0x01
#define ADS1015_REG_LO_THRESH           0x02
#define ADS1015_REG_HI_THRESH           0x03

// ADS1015 configuration bits
#define ADS1015_CONFIG_OS_SINGLE        0x8000  // Start single conversion
#define ADS1015_CONFIG_MUX_DIFF_0_1     0x0000  // Differential P = AIN0, N = AIN1
#define ADS1015_CONFIG_MUX_DIFF_0_3     0x1000  // Differential P = AIN0, N = AIN3
#define ADS1015_CONFIG_MUX_DIFF_1_3     0x2000  // Differential P = AIN1, N = AIN3
#define ADS1015_CONFIG_MUX_DIFF_2_3     0x3000  // Differential P = AIN2, N = AIN3
#define ADS1015_CONFIG_MUX_SINGLE_0     0x4000  // Single-ended AIN0
#define ADS1015_CONFIG_MUX_SINGLE_1     0x5000  // Single-ended AIN1
#define ADS1015_CONFIG_MUX_SINGLE_2     0x6000  // Single-ended AIN2
#define ADS1015_CONFIG_MUX_SINGLE_3     0x7000  // Single-ended AIN3

#define ADS1015_CONFIG_PGA_6_144V       0x0000  // +/-6.144V range = Gain 2/3
#define ADS1015_CONFIG_PGA_4_096V       0x0200  // +/-4.096V range = Gain 1
#define ADS1015_CONFIG_PGA_2_048V       0x0400  // +/-2.048V range = Gain 2 (default)
#define ADS1015_CONFIG_PGA_1_024V       0x0600  // +/-1.024V range = Gain 4
#define ADS1015_CONFIG_PGA_0_512V       0x0800  // +/-0.512V range = Gain 8
#define ADS1015_CONFIG_PGA_0_256V       0x0A00  // +/-0.256V range = Gain 16

#define ADS1015_CONFIG_MODE_CONTIN      0x0000  // Continuous conversion mode
#define ADS1015_CONFIG_MODE_SINGLE      0x0100  // Power-down single-shot mode (default)

#define ADS1015_CONFIG_DR_128SPS        0x0000  // 128 samples per second
#define ADS1015_CONFIG_DR_250SPS        0x0020  // 250 samples per second
#define ADS1015_CONFIG_DR_490SPS        0x0040  // 490 samples per second
#define ADS1015_CONFIG_DR_920SPS        0x0060  // 920 samples per second
#define ADS1015_CONFIG_DR_1600SPS       0x0080  // 1600 samples per second (default)
#define ADS1015_CONFIG_DR_2400SPS       0x00A0  // 2400 samples per second
#define ADS1015_CONFIG_DR_3300SPS       0x00C0  // 3300 samples per second

#define ADS1015_CONFIG_CMODE_TRAD       0x0000  // Traditional comparator with hysteresis (default)
#define ADS1015_CONFIG_CMODE_WINDOW     0x0010  // Window comparator

#define ADS1015_CONFIG_CPOL_ACTVLOW     0x0000  // ALERT/RDY pin is low when active (default)
#define ADS1015_CONFIG_CPOL_ACTVHI      0x0008  // ALERT/RDY pin is high when active

#define ADS1015_CONFIG_CLATCH_NONLAT    0x0000  // Non-latching comparator (default)
#define ADS1015_CONFIG_CLATCH_LATCH     0x0004  // Latching comparator

#define ADS1015_CONFIG_CQUE_1CONV       0x0000  // Assert ALERT/RDY after one conversions
#define ADS1015_CONFIG_CQUE_2CONV       0x0001  // Assert ALERT/RDY after two conversions
#define ADS1015_CONFIG_CQUE_4CONV       0x0002  // Assert ALERT/RDY after four conversions
#define ADS1015_CONFIG_CQUE_NONE        0x0003  // Disable the comparator and put ALERT/RDY in high state (default)

// GPIO pin for heater control (like GPIO24 in EnviroPlus)
#define MICS6814_HEATER_PIN             24

////////////////////////////////////////////////////////////////////////////////////////////////////
// Structures
////////////////////////////////////////////////////////////////////////////////////////////////////
typedef struct {
    float oxidising;    // Oxidising gases resistance (Ohms)
    float reducing;     // Reducing gases resistance (Ohms) 
    float nh3;          // NH3/Ammonia resistance (Ohms)
    float adc;          // Additional ADC reading (Volts)
} mics6814_reading_t;

typedef struct {
    uint8_t i2c_address;
    bool is_setup;
    bool is_available;
    bool adc_enabled;
    float adc_gain;
    uint16_t sample_rate;
} gas6814_t;

////////////////////////////////////////////////////////////////////////////////////////////////////
// Function declarations
////////////////////////////////////////////////////////////////////////////////////////////////////

// Setup and initialization
esp_err_t gas6814_setup(gas6814_t *gas);
bool gas6814_available(gas6814_t *gas);
esp_err_t gas6814_cleanup(gas6814_t *gas);

// Configuration
void gas6814_enable_adc(gas6814_t *gas, bool value);
void gas6814_set_adc_gain(gas6814_t *gas, float value);

// Reading functions
mics6814_reading_t gas6814_read_all(gas6814_t *gas);
float gas6814_read_oxidising(gas6814_t *gas);
float gas6814_read_reducing(gas6814_t *gas);
float gas6814_read_nh3(gas6814_t *gas);
float gas6814_read_adc(gas6814_t *gas);

// ADS1015 ADC functions
esp_err_t ads1015_init(gas6814_t *gas);
esp_err_t ads1015_set_mode(gas6814_t *gas, bool single_shot);
esp_err_t ads1015_set_programmable_gain(gas6814_t *gas, float gain);
esp_err_t ads1015_set_sample_rate(gas6814_t *gas, uint16_t rate);
float ads1015_get_voltage(gas6814_t *gas, uint8_t channel);

// Low-level ADS1015 I2C functions
esp_err_t ads1015_write_reg(uint8_t address, uint8_t reg, uint16_t data);
esp_err_t ads1015_read_reg(uint8_t address, uint8_t reg, uint16_t *data);

#endif
