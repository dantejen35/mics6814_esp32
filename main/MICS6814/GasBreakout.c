#include "GasBreakout.h"
#include <string.h>
#include <math.h>

static const char *TAG = "GasBreakout";

// Helper function to constrain float values
static float constrain_float(float value, float min_val, float max_val) {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

// Initialization
bool gasbreakout_init(gasbreakout_t* gas, i2c_port_t i2c_port, uint8_t address, 
                      float brightness, uint32_t timeout_ms, int8_t interrupt_pin, bool debug) {
    if (!gas) return false;
    
    memset(gas, 0, sizeof(gasbreakout_t));
    gas->brightness = brightness;
    gas->pwm_period = 0;
    
    // Initialize the underlying IOExpander
    return mics6814_ioexpander_init(&gas->ioe, i2c_port, address, timeout_ms, interrupt_pin, debug);
}

bool gasbreakout_begin(gasbreakout_t* gas, bool skip_chip_id_check) {
    if (!gas) return false;
    
    ESP_LOGI(TAG, "Initializing GasBreakout sensor");
    
    if (!mics6814_ioexpander_begin(&gas->ioe, skip_chip_id_check)) {
        ESP_LOGE(TAG, "Failed to initialize IOExpander");
        return false;
    }
    
    // Set up gas sensor pins (equivalent to original GasBreakout::initialise())
    ioexpander_set_mode(&gas->ioe, MICS6814_RED, PIN_ADC, false, false);
    ioexpander_set_mode(&gas->ioe, MICS6814_NH3, PIN_ADC, false, false);
    ioexpander_set_mode(&gas->ioe, MICS6814_OX, PIN_ADC, false, false);
    
    ioexpander_set_mode(&gas->ioe, PIN_HEATER_EN, PIN_OUT, false, false);
    ioexpander_output(&gas->ioe, PIN_HEATER_EN, 0, false); // LOW = heater off initially
    
    gasbreakout_set_brightness(gas, gas->brightness);
    
    ioexpander_set_pwm_control(&gas->ioe, 2); // PWM as fast as we can to avoid LED flicker
    
    // Set up RGB LED pins as PWM
    ioexpander_set_mode(&gas->ioe, PIN_RED, PIN_PWM, false, INVERT_OUTPUT);
    ioexpander_set_mode(&gas->ioe, PIN_GREEN, PIN_PWM, false, INVERT_OUTPUT);
    ioexpander_set_mode(&gas->ioe, PIN_BLUE, PIN_PWM, false, INVERT_OUTPUT);
    
    gas->initialized = true;
    ESP_LOGI(TAG, "GasBreakout sensor initialized successfully");
    
    return true;
}

// IOExpander pass-through functions
void gasbreakout_set_addr(gasbreakout_t* gas, uint8_t i2c_addr) {
    if (!gas) return;
    ioexpander_set_addr(&gas->ioe, i2c_addr);
}

void gasbreakout_set_pwm_period(gasbreakout_t* gas, uint16_t value, bool load) {
    if (!gas) return;
    gas->pwm_period = value;
    ioexpander_set_pwm_period(&gas->ioe, gas->pwm_period, load);
}

// Gas sensor specific functions
void gasbreakout_set_brightness(gasbreakout_t* gas, float brightness) {
    if (!gas) return;
    
    gas->brightness = constrain_float(brightness, 0.01f, 1.0f);
    
    // Calculate a period large enough to get 0-255 steps at the desired brightness
    uint16_t period = (uint16_t)(255.0f / gas->brightness);
    
    gasbreakout_set_pwm_period(gas, period, true);
}

void gasbreakout_set_rgb(gasbreakout_t* gas, uint8_t r, uint8_t g, uint8_t b) {
    if (!gas) return;
    
    // Hold off PWM load until the last one
    ioexpander_output(&gas->ioe, PIN_RED, r, false);
    ioexpander_output(&gas->ioe, PIN_GREEN, g, false);
    ioexpander_output(&gas->ioe, PIN_BLUE, b, true); // Load all 3 PWMs
}

void gasbreakout_set_single(gasbreakout_t* gas, uint8_t pin, uint8_t value) {
    if (!gas) return;
    
    uint16_t pwm_value = (uint16_t)((value * gas->pwm_period) / 255.0f);
    ioexpander_output(&gas->ioe, pin, pwm_value, true);
}

void gasbreakout_set_red(gasbreakout_t* gas, uint8_t r) {
    gasbreakout_set_single(gas, PIN_RED, r);
}

void gasbreakout_set_green(gasbreakout_t* gas, uint8_t g) {
    gasbreakout_set_single(gas, PIN_GREEN, g);
}

void gasbreakout_set_blue(gasbreakout_t* gas, uint8_t b) {
    gasbreakout_set_single(gas, PIN_BLUE, b);
}

void gasbreakout_set_heater(gasbreakout_t* gas, bool value) {
    if (!gas) return;
    
    // Note: Original code uses inverted logic (LOW = on, HIGH = off)
    uint16_t state = value ? 0 : 1; // LOW for on, HIGH for off
    ioexpander_output(&gas->ioe, PIN_HEATER_EN, state, false);
    
    ESP_LOGI(TAG, "Heater %s", value ? "ON" : "OFF");
}

// Gas reading functions
float gasbreakout_read_gas(gasbreakout_t* gas, uint8_t channel, uint32_t adc_timeout) {
    if (!gas) return 0.0f;
    
    float vref = ioexpander_get_adc_vref(&gas->ioe);
    float vgas = ioexpander_input_as_voltage(&gas->ioe, channel, adc_timeout);
    float resistance = 0.0f;
    
    if (vref > 0 && vgas >= 0 && vref != vgas) {
        // Calculate resistance using the formula from original code:
        // R = (Vgas * 56000) / (Vref - Vgas)
        resistance = (vgas * 56000.0f) / (vref - vgas);
    }
    
    return resistance;
}

gasbreakout_reading_t gasbreakout_read_all(gasbreakout_t* gas, uint32_t adc_timeout) {
    gasbreakout_reading_t reading = {0};
    
    if (!gas) return reading;
    
    reading.reducing = gasbreakout_read_reducing(gas, adc_timeout);
    reading.nh3 = gasbreakout_read_nh3(gas, adc_timeout);
    reading.oxidising = gasbreakout_read_oxidising(gas, adc_timeout);
    reading.ref = gasbreakout_read_ref(gas, adc_timeout);
    
    return reading;
}

float gasbreakout_read_reducing(gasbreakout_t* gas, uint32_t adc_timeout) {
    return gasbreakout_read_gas(gas, MICS6814_RED, adc_timeout);
}

float gasbreakout_read_nh3(gasbreakout_t* gas, uint32_t adc_timeout) {
    return gasbreakout_read_gas(gas, MICS6814_NH3, adc_timeout);
}

float gasbreakout_read_oxidising(gasbreakout_t* gas, uint32_t adc_timeout) {
    return gasbreakout_read_gas(gas, MICS6814_OX, adc_timeout);
}

float gasbreakout_read_ref(gasbreakout_t* gas, uint32_t adc_timeout) {
    if (!gas) return 0.0f;
    
    float ref = ioexpander_input_as_voltage(&gas->ioe, MICS6814_VREF, adc_timeout);
    
    if (ref < 0) {
        ref = 0.0f;
    }
    
    return ref;
}
