#include "MiCS6814-I2C.h"

static const char *TAG = "MICS6814";

// Initialization functions (equivalent to Arduino GasBreakout example)
bool mics6814_begin(mics6814_sensor_t* sensor) {
    return mics6814_begin_with_address(sensor, MICS6814_DEFAULT_I2C_ADDRESS);
}

bool mics6814_begin_with_address(mics6814_sensor_t* sensor, uint8_t address) {
    if (!sensor) return false;
    
    ESP_LOGI(TAG, "Initializing MICS6814 at address 0x%02X", address);
    
    // Initialize GasBreakout structure (equivalent to Arduino: GasBreakout gas(Wire, 0x19))
    if (!gasbreakout_init(sensor, I2C_NUM_0, address, MICS6814_DEFAULT_BRIGHTNESS, 
                         MICS6814_DEFAULT_ADC_TIMEOUT, -1, false)) {
        ESP_LOGE(TAG, "Failed to initialize GasBreakout structure");
        return false;
    }
    
    // Initialize the sensor (equivalent to Arduino: gas.initialise())
    if (!gasbreakout_begin(sensor, false)) {
        ESP_LOGE(TAG, "MICS6814 - Not Initialised");
        return false;
    }
    
    ESP_LOGI(TAG, "MICS6814 - Initialised");
    return true;
}

// Power control (equivalent to Arduino gas.setHeater())
void mics6814_power_on(mics6814_sensor_t* sensor) {
    if (!sensor) return;
    gasbreakout_set_heater(sensor, true);
}

void mics6814_power_off(mics6814_sensor_t* sensor) {
    if (!sensor) return;
    gasbreakout_set_heater(sensor, false);
}

// RGB LED control
void mics6814_set_brightness(mics6814_sensor_t* sensor, float brightness) {
    if (!sensor) return;
    gasbreakout_set_brightness(sensor, brightness);
}

void mics6814_set_rgb(mics6814_sensor_t* sensor, uint8_t r, uint8_t g, uint8_t b) {
    if (!sensor) return;
    gasbreakout_set_rgb(sensor, r, g, b);
}

void mics6814_set_red(mics6814_sensor_t* sensor, uint8_t r) {
    if (!sensor) return;
    gasbreakout_set_red(sensor, r);
}

void mics6814_set_green(mics6814_sensor_t* sensor, uint8_t g) {
    if (!sensor) return;
    gasbreakout_set_green(sensor, g);
}

void mics6814_set_blue(mics6814_sensor_t* sensor, uint8_t b) {
    if (!sensor) return;
    gasbreakout_set_blue(sensor, b);
}

// Gas reading functions (equivalent to Arduino gas.readAll(), etc.)
mics6814_reading_t mics6814_read_all(mics6814_sensor_t* sensor) {
    mics6814_reading_t reading = {0};
    if (!sensor) return reading;
    
    // This is equivalent to the Arduino example:
    // GasBreakout::Reading reading;
    // reading = gas.readAll();
    return gasbreakout_read_all(sensor, MICS6814_DEFAULT_ADC_TIMEOUT);
}

float mics6814_read_reducing(mics6814_sensor_t* sensor) {
    if (!sensor) return 0.0f;
    return gasbreakout_read_reducing(sensor, MICS6814_DEFAULT_ADC_TIMEOUT);
}

float mics6814_read_nh3(mics6814_sensor_t* sensor) {
    if (!sensor) return 0.0f;
    return gasbreakout_read_nh3(sensor, MICS6814_DEFAULT_ADC_TIMEOUT);
}

float mics6814_read_oxidising(mics6814_sensor_t* sensor) {
    if (!sensor) return 0.0f;
    return gasbreakout_read_oxidising(sensor, MICS6814_DEFAULT_ADC_TIMEOUT);
}

float mics6814_read_ref(mics6814_sensor_t* sensor) {
    if (!sensor) return 0.0f;
    return gasbreakout_read_ref(sensor, MICS6814_DEFAULT_ADC_TIMEOUT);
}

// Raw resistance readings (for debugging)
uint16_t mics6814_get_resistance_nh3(mics6814_sensor_t* sensor) {
    if (!sensor) return 0;
    int16_t adc = ioexpander_input(&sensor->ioe, MICS6814_NH3, MICS6814_DEFAULT_ADC_TIMEOUT);
    return (adc < 0) ? 0 : (uint16_t)adc;
}

uint16_t mics6814_get_resistance_red(mics6814_sensor_t* sensor) {
    if (!sensor) return 0;
    int16_t adc = ioexpander_input(&sensor->ioe, MICS6814_RED, MICS6814_DEFAULT_ADC_TIMEOUT);
    return (adc < 0) ? 0 : (uint16_t)adc;
}

uint16_t mics6814_get_resistance_ox(mics6814_sensor_t* sensor) {
    if (!sensor) return 0;
    int16_t adc = ioexpander_input(&sensor->ioe, MICS6814_OX, MICS6814_DEFAULT_ADC_TIMEOUT);
    return (adc < 0) ? 0 : (uint16_t)adc;
}

// Gas concentration calculations (example formulas - these need proper calibration)
// These functions convert resistance readings to gas concentrations in ppm
// The formulas are examples and should be calibrated with known gas standards

float mics6814_measure_co(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example CO calculation (needs calibration with CO standards)
    // This is a simplified power law: ppm = a * (Rs/R0)^b
    float ratio = resistance / 100000.0f; // Base resistance in clean air
    if (ratio <= 0) return 0.0f;
    
    // Example formula - adjust coefficients based on calibration
    return powf(10, (log10f(ratio) - 0.8f) / -0.5f);
}

float mics6814_measure_no2(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_oxidising(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example NO2 calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) + 0.9f) / 0.6f);
}

float mics6814_measure_nh3(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_nh3(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example NH3 calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 1.1f) / -0.4f);
}

float mics6814_measure_c3h8(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example propane calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 0.6f) / -0.7f);
}

float mics6814_measure_c4h10(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example butane calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 0.5f) / -0.8f);
}

float mics6814_measure_ch4(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example methane calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 0.7f) / -0.6f);
}

float mics6814_measure_h2(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example hydrogen calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 1.0f) / -0.3f);
}

float mics6814_measure_c2h5oh(mics6814_sensor_t* sensor) {
    float resistance = mics6814_read_reducing(sensor);
    if (resistance <= 0) return 0.0f;
    
    // Example ethanol calculation (needs calibration)
    float ratio = resistance / 100000.0f;
    if (ratio <= 0) return 0.0f;
    
    return powf(10, (log10f(ratio) - 0.4f) / -0.9f);
}