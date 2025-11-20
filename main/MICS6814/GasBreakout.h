#ifndef _GASBREAKOUT_H
#define _GASBREAKOUT_H

#include "IOExpander.h"

#ifdef __cplusplus
extern "C" {
#endif

// Constants (from original GasBreakout.h)
#define GASBREAKOUT_DEFAULT_I2C_ADDRESS     0x19
#define GASBREAKOUT_DEFAULT_BRIGHTNESS      1.0f
#define GASBREAKOUT_DEFAULT_ADC_TIMEOUT     1000  // ms

// Pin definitions (from original)
#define PIN_RED             3
#define PIN_GREEN           7
#define PIN_BLUE            2
#define MICS6814_VREF       14
#define MICS6814_RED        13
#define MICS6814_NH3        11
#define MICS6814_OX         12
#define PIN_HEATER_EN       1

#define INVERT_OUTPUT       true  // true for common cathode, false for common anode

// Reading structure
typedef struct {
    float ref;
    float reducing;
    float nh3;
    float oxidising;
} gasbreakout_reading_t;

// Main GasBreakout structure
typedef struct {
    ioexpander_t ioe;
    float brightness;
    uint16_t pwm_period;
    bool initialized;
} gasbreakout_t;

// Function prototypes

// Initialization
bool gasbreakout_init(gasbreakout_t* gas, i2c_port_t i2c_port, uint8_t address, 
                      float brightness, uint32_t timeout_ms, int8_t interrupt_pin, bool debug);
bool gasbreakout_begin(gasbreakout_t* gas, bool skip_chip_id_check);

// IOExpander pass-through functions
void gasbreakout_set_addr(gasbreakout_t* gas, uint8_t i2c_addr);
void gasbreakout_set_pwm_period(gasbreakout_t* gas, uint16_t value, bool load);

// Gas sensor specific functions
void gasbreakout_set_brightness(gasbreakout_t* gas, float brightness);
void gasbreakout_set_rgb(gasbreakout_t* gas, uint8_t r, uint8_t g, uint8_t b);
void gasbreakout_set_red(gasbreakout_t* gas, uint8_t r);
void gasbreakout_set_green(gasbreakout_t* gas, uint8_t g);
void gasbreakout_set_blue(gasbreakout_t* gas, uint8_t b);
void gasbreakout_set_heater(gasbreakout_t* gas, bool value);

// Gas reading functions (equivalent to Arduino readAll(), readReducing(), etc.)
gasbreakout_reading_t gasbreakout_read_all(gasbreakout_t* gas, uint32_t adc_timeout);
float gasbreakout_read_reducing(gasbreakout_t* gas, uint32_t adc_timeout);
float gasbreakout_read_nh3(gasbreakout_t* gas, uint32_t adc_timeout);
float gasbreakout_read_oxidising(gasbreakout_t* gas, uint32_t adc_timeout);
float gasbreakout_read_ref(gasbreakout_t* gas, uint32_t adc_timeout);

// Private helper functions
float gasbreakout_read_gas(gasbreakout_t* gas, uint8_t channel, uint32_t adc_timeout);
void gasbreakout_set_single(gasbreakout_t* gas, uint8_t pin, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif // _GASBREAKOUT_H
