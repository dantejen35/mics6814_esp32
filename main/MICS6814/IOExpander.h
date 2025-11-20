#ifndef _IOEXPANDER_H
#define _IOEXPANDER_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

// Constants
#define IOEXPANDER_DEFAULT_I2C_ADDRESS  0x18
#define IOEXPANDER_CHIP_ID              0xE26A
#define IOEXPANDER_CHIP_VERSION         2
#define IOEXPANDER_NUM_PINS             14

// Register definitions (from original IOExpander.h)
#define REG_CHIP_ID_L       0xfa
#define REG_CHIP_ID_H       0xfb
#define REG_VERSION         0xfc

// Rotary encoder registers
#define REG_ENC_EN          0x04
#define BIT_ENC_EN_1        0
#define BIT_ENC_MICROSTEP_1 1
#define BIT_ENC_EN_2        2
#define BIT_ENC_MICROSTEP_2 3
#define BIT_ENC_EN_3        4
#define BIT_ENC_MICROSTEP_3 5
#define BIT_ENC_EN_4        6
#define BIT_ENC_MICROSTEP_4 7

#define REG_ENC_1_CFG       0x05
#define REG_ENC_1_COUNT     0x06
#define REG_ENC_2_CFG       0x07
#define REG_ENC_2_COUNT     0x08
#define REG_ENC_3_CFG       0x09
#define REG_ENC_3_COUNT     0x0A
#define REG_ENC_4_CFG       0x0B
#define REG_ENC_4_COUNT     0x0C

// Cap touch registers
#define REG_CAPTOUCH_EN     0x0D
#define REG_CAPTOUCH_CFG    0x0E
#define REG_CAPTOUCH_0      0x0F

// Switch counters
#define REG_SWITCH_EN_P0    0x17
#define REG_SWITCH_EN_P1    0x18
#define REG_SWITCH_P00      0x19
#define REG_SWITCH_P10      0x21

// Main registers
#define REG_P0              0x40
#define REG_P1              0x50
#define REG_P2              0x60
#define REG_P3              0x70

// Mode registers
#define REG_P0M1            0x71
#define REG_P0M2            0x72
#define REG_P1M1            0x73
#define REG_P1M2            0x74
#define REG_P3M1            0x6c
#define REG_P3M2            0x6d

// Schmitt trigger registers (Page 1)
#define REG_P0S             0xc2
#define REG_P1S             0xc4
#define REG_P3S             0xc0

// ADC registers
#define REG_ADCCON0         0xa8
#define REG_ADCCON1         0xa1
#define REG_ADCCON2         0xa2
#define REG_ADCRH           0x83
#define REG_ADCRL           0x82
#define REG_AINDIDS         0xb6

// PWM registers
#define REG_PWMCON0         0x98
#define REG_PWMCON1         0x9f
#define REG_PWMPL           0x99
#define REG_PWMPH           0x91
#define REG_PWM0L           0x9a
#define REG_PWM0H           0x92
#define REG_PWM1L           0x9b
#define REG_PWM1H           0x93
#define REG_PWM2L           0x9c
#define REG_PWM2H           0x94
#define REG_PWM3L           0x9d
#define REG_PWM3H           0x95
#define REG_PWM4L           0xca
#define REG_PWM4H           0xc7
#define REG_PWM5L           0xcb
#define REG_PWM5H           0xc8

// IO control registers
#define REG_PIOCON0         0x9e
#define REG_PIOCON1         0xc9
#define REG_PNP             0x96

// Interrupt registers
#define REG_INT             0xf9
#define MASK_INT_TRIG       0x1
#define MASK_INT_OUT        0x2
#define BIT_INT_TRIGD       0
#define BIT_INT_OUT_EN      1
#define BIT_INT_PIN_SWAP    2

#define REG_INT_MASK_P0     0x00
#define REG_INT_MASK_P1     0x01
#define REG_INT_MASK_P3     0x03

// Control register
#define REG_CTRL            0xfe
#define MASK_CTRL_SLEEP     0x1
#define MASK_CTRL_RESET     0x2
#define MASK_CTRL_FREAD     0x4
#define MASK_CTRL_FWRITE    0x8
#define MASK_CTRL_ADDRWR    0x10

// Pin modes
#define PIN_MODE_IO         0b00000
#define PIN_MODE_QB         0b00000   // Quasi-Bidirectional mode
#define PIN_MODE_PP         0b00001   // Push-Pull mode
#define PIN_MODE_IN         0b00010   // Input-only (high-impedance)
#define PIN_MODE_PU         0b10000   // Input (with pull-up)
#define PIN_MODE_OD         0b00011   // Open-Drain mode
#define PIN_MODE_PWM        0b00101   // PWM, Output, Push-Pull mode
#define PIN_MODE_ADC        0b01010   // ADC, Input-only (high-impedance)

// Public pin mode constants
#define PIN_IN              PIN_MODE_IN
#define PIN_IN_PULL_UP      PIN_MODE_PU
#define PIN_IN_PU           PIN_MODE_PU
#define PIN_OUT             PIN_MODE_PP
#define PIN_PWM             PIN_MODE_PWM
#define PIN_ADC             PIN_MODE_ADC

// Pin types
typedef enum {
    TYPE_IO         = 0b00,
    TYPE_PWM        = 0b01,
    TYPE_ADC        = 0b10,
    TYPE_ADC_OR_PWM = 0b11
} ioexpander_pin_type_t;

// Pin configuration structure
typedef struct {
    ioexpander_pin_type_t type;
    uint8_t mode;
    uint8_t port;
    uint8_t pin;
    uint8_t adc_channel;
    uint8_t pwm_channel;
    uint8_t reg_m1;
    uint8_t reg_m2;
    uint8_t reg_p;
    uint8_t reg_ps;
    uint8_t reg_int_mask_p;
    uint8_t reg_io_pwm;
    uint8_t reg_pwml;
    uint8_t reg_pwmh;
} ioexpander_pin_t;

// Main IOExpander structure
typedef struct {
    uint8_t i2c_address;
    i2c_port_t i2c_port;
    bool debug;
    float vref;
    uint32_t timeout_ms;
    int8_t interrupt_pin;
    int16_t encoder_offset[4];
    int16_t encoder_last[4];
    ioexpander_pin_t pins[IOEXPANDER_NUM_PINS];
    bool initialized;
} ioexpander_t;

// Function prototypes

// Initialization
bool mics6814_ioexpander_init(ioexpander_t* ioe, i2c_port_t i2c_port, uint8_t address, 
                              uint32_t timeout_ms, int8_t interrupt_pin, bool debug);
bool mics6814_ioexpander_begin(ioexpander_t* ioe, bool skip_chip_id_check);

// Chip information
uint16_t ioexpander_get_chip_id(ioexpander_t* ioe);
void ioexpander_set_addr(ioexpander_t* ioe, uint8_t i2c_addr);

// ADC reference voltage
float ioexpander_get_adc_vref(ioexpander_t* ioe);
void ioexpander_set_adc_vref(ioexpander_t* ioe, float vref);

// Interrupt control
void ioexpander_enable_interrupt_out(ioexpander_t* ioe, bool pin_swap);
void ioexpander_disable_interrupt_out(ioexpander_t* ioe);
uint8_t ioexpander_get_interrupt_flag(ioexpander_t* ioe);
void ioexpander_clear_interrupt_flag(ioexpander_t* ioe);
bool ioexpander_set_pin_interrupt(ioexpander_t* ioe, uint8_t pin, bool enabled);

// PWM control
void ioexpander_pwm_load(ioexpander_t* ioe, bool wait_for_load);
bool ioexpander_pwm_loading(ioexpander_t* ioe);
void ioexpander_pwm_clear(ioexpander_t* ioe, bool wait_for_clear);
bool ioexpander_pwm_clearing(ioexpander_t* ioe);
bool ioexpander_set_pwm_control(ioexpander_t* ioe, uint8_t divider);
void ioexpander_set_pwm_period(ioexpander_t* ioe, uint16_t value, bool load);

// Pin control
uint8_t ioexpander_get_mode(ioexpander_t* ioe, uint8_t pin);
void ioexpander_set_mode(ioexpander_t* ioe, uint8_t pin, uint8_t mode, 
                         bool schmitt_trigger, bool invert);
int16_t ioexpander_input(ioexpander_t* ioe, uint8_t pin, uint32_t adc_timeout);
float ioexpander_input_as_voltage(ioexpander_t* ioe, uint8_t pin, uint32_t adc_timeout);
void ioexpander_output(ioexpander_t* ioe, uint8_t pin, uint16_t value, bool load);

// Rotary encoder
void ioexpander_setup_rotary_encoder(ioexpander_t* ioe, uint8_t channel, 
                                      uint8_t pin_a, uint8_t pin_b, uint8_t pin_c, 
                                      bool count_microsteps);
int16_t ioexpander_read_rotary_encoder(ioexpander_t* ioe, uint8_t channel);

// Low-level I2C functions
esp_err_t ioexpander_i2c_read8(ioexpander_t* ioe, uint8_t reg, uint8_t* data);
esp_err_t ioexpander_i2c_write8(ioexpander_t* ioe, uint8_t reg, uint8_t data);
uint8_t ioexpander_get_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit);
void ioexpander_set_bits(ioexpander_t* ioe, uint8_t reg, uint8_t bits);
void ioexpander_set_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit);
void ioexpander_clr_bits(ioexpander_t* ioe, uint8_t reg, uint8_t bits);
void ioexpander_clr_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit);
void ioexpander_change_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit, bool state);

// Utility functions
void ioexpander_wait_for_flash(ioexpander_t* ioe);

#ifdef __cplusplus
}
#endif

#endif // _IOEXPANDER_H
