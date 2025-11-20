#ifndef _MICS6814_I2C_H
#define _MICS6814_I2C_H

#include "GasBreakout.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

// Constants
#define MICS6814_DEFAULT_I2C_ADDRESS    0x19
#define MICS6814_DEFAULT_ADC_TIMEOUT    1000  // ms
#define MICS6814_DEFAULT_BRIGHTNESS     1.0f

// Sensor structure (wrapper around GasBreakout)
typedef gasbreakout_t mics6814_sensor_t;

// Reading structure (same as GasBreakout)
typedef gasbreakout_reading_t mics6814_reading_t;

// Function prototypes (wrappers around GasBreakout functions)

// Initialization (equivalent to Arduino GasBreakout gas(Wire, 0x19); gas.initialise())
bool mics6814_begin(mics6814_sensor_t* sensor);
bool mics6814_begin_with_address(mics6814_sensor_t* sensor, uint8_t address);

// Power control (equivalent to gas.setHeater(true/false))
void mics6814_power_on(mics6814_sensor_t* sensor);
void mics6814_power_off(mics6814_sensor_t* sensor);

// RGB LED control
void mics6814_set_brightness(mics6814_sensor_t* sensor, float brightness);
void mics6814_set_rgb(mics6814_sensor_t* sensor, uint8_t r, uint8_t g, uint8_t b);
void mics6814_set_red(mics6814_sensor_t* sensor, uint8_t r);
void mics6814_set_green(mics6814_sensor_t* sensor, uint8_t g);
void mics6814_set_blue(mics6814_sensor_t* sensor, uint8_t b);

// Gas reading functions (equivalent to gas.readAll(), gas.readReducing(), etc.)
mics6814_reading_t mics6814_read_all(mics6814_sensor_t* sensor);
float mics6814_read_reducing(mics6814_sensor_t* sensor);
float mics6814_read_nh3(mics6814_sensor_t* sensor);
float mics6814_read_oxidising(mics6814_sensor_t* sensor);
float mics6814_read_ref(mics6814_sensor_t* sensor);

// Raw resistance readings (for debugging)
uint16_t mics6814_get_resistance_nh3(mics6814_sensor_t* sensor);
uint16_t mics6814_get_resistance_red(mics6814_sensor_t* sensor);
uint16_t mics6814_get_resistance_ox(mics6814_sensor_t* sensor);

// Gas concentration calculations (example formulas - need calibration)
float mics6814_measure_co(mics6814_sensor_t* sensor);
float mics6814_measure_no2(mics6814_sensor_t* sensor);
float mics6814_measure_nh3(mics6814_sensor_t* sensor);
float mics6814_measure_c3h8(mics6814_sensor_t* sensor);
float mics6814_measure_c4h10(mics6814_sensor_t* sensor);
float mics6814_measure_ch4(mics6814_sensor_t* sensor);
float mics6814_measure_h2(mics6814_sensor_t* sensor);
float mics6814_measure_c2h5oh(mics6814_sensor_t* sensor);

#ifdef __cplusplus
}
#endif

#endif // _MICS6814_I2C_H
