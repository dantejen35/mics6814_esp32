#include "IOExpander.h"
#include <string.h>

static const char *TAG = "IOExpander";

// Static lookup tables (from original IOExpander.cpp)
static const uint8_t BIT_ADDRESSED_REGS[] = {REG_P0, REG_P1, REG_P2, REG_P3};
static const uint8_t NUM_BIT_ADDRESSED_REGISTERS = 4;

static const uint8_t ENC_CFG[] = {REG_ENC_1_CFG, REG_ENC_2_CFG, REG_ENC_3_CFG, REG_ENC_4_CFG};
static const uint8_t ENC_COUNT[] = {REG_ENC_1_COUNT, REG_ENC_2_COUNT, REG_ENC_3_COUNT, REG_ENC_4_COUNT};

static const uint8_t PxM1[] = {REG_P0M1, REG_P1M1, 0xFF, REG_P3M1};
static const uint8_t PxM2[] = {REG_P0M2, REG_P1M2, 0xFF, REG_P3M2};
static const uint8_t Px[] = {REG_P0, REG_P1, 0xFF, REG_P3};
static const uint8_t PxS[] = {REG_P0S, REG_P1S, 0xFF, REG_P3S};
static const uint8_t MASK_P[] = {REG_INT_MASK_P0, REG_INT_MASK_P1, 0xFF, REG_INT_MASK_P3};

static const uint8_t PWML[] = {REG_PWM0L, REG_PWM1L, REG_PWM2L, REG_PWM3L, REG_PWM4L, REG_PWM5L};
static const uint8_t PWMH[] = {REG_PWM0H, REG_PWM1H, REG_PWM2H, REG_PWM3H, REG_PWM4H, REG_PWM5H};

static const char* MODE_NAMES[] = {"IO", "PWM", "ADC"};
static const char* GPIO_NAMES[] = {"QB", "PP", "IN", "OD"};
static const char* STATE_NAMES[] = {"LOW", "HIGH"};

// Helper function to create pin configuration
static ioexpander_pin_t create_pin_io(uint8_t port, uint8_t pin) {
    ioexpander_pin_t p = {0};
    p.type = TYPE_IO;
    p.mode = 0;
    p.port = port;
    p.pin = pin;
    p.adc_channel = 0;
    p.pwm_channel = 0;
    p.reg_m1 = PxM1[port];
    p.reg_m2 = PxM2[port];
    p.reg_p = Px[port];
    p.reg_ps = PxS[port];
    p.reg_int_mask_p = MASK_P[port];
    p.reg_io_pwm = 0;
    p.reg_pwml = 0;
    p.reg_pwmh = 0;
    return p;
}

static ioexpander_pin_t create_pin_pwm(uint8_t port, uint8_t pin, uint8_t pwm_channel, uint8_t reg_io_pwm) {
    ioexpander_pin_t p = create_pin_io(port, pin);
    p.type = TYPE_PWM;
    p.pwm_channel = pwm_channel;
    p.reg_io_pwm = reg_io_pwm;
    p.reg_pwml = PWML[pwm_channel];
    p.reg_pwmh = PWMH[pwm_channel];
    return p;
}

static ioexpander_pin_t create_pin_adc(uint8_t port, uint8_t pin, uint8_t adc_channel) {
    ioexpander_pin_t p = create_pin_io(port, pin);
    p.type = TYPE_ADC;
    p.adc_channel = adc_channel;
    return p;
}

static ioexpander_pin_t create_pin_adc_or_pwm(uint8_t port, uint8_t pin, uint8_t adc_channel, 
                                               uint8_t pwm_channel, uint8_t reg_io_pwm) {
    ioexpander_pin_t p = create_pin_pwm(port, pin, pwm_channel, reg_io_pwm);
    p.type = TYPE_ADC_OR_PWM;
    p.adc_channel = adc_channel;
    return p;
}

// Initialize pin configuration table (from original IOExpander constructor)
static void init_pin_table(ioexpander_t* ioe) {
    ioe->pins[0] = create_pin_pwm(1, 5, 5, REG_PIOCON1);
    ioe->pins[1] = create_pin_pwm(1, 0, 2, REG_PIOCON0);
    ioe->pins[2] = create_pin_pwm(1, 2, 0, REG_PIOCON0);
    ioe->pins[3] = create_pin_pwm(1, 4, 1, REG_PIOCON1);
    ioe->pins[4] = create_pin_pwm(0, 0, 3, REG_PIOCON0);
    ioe->pins[5] = create_pin_pwm(0, 1, 4, REG_PIOCON0);
    ioe->pins[6] = create_pin_adc_or_pwm(1, 1, 7, 1, REG_PIOCON0);
    ioe->pins[7] = create_pin_adc_or_pwm(0, 3, 6, 5, REG_PIOCON0);
    ioe->pins[8] = create_pin_adc_or_pwm(0, 4, 5, 3, REG_PIOCON1);
    ioe->pins[9] = create_pin_adc(3, 0, 1);
    ioe->pins[10] = create_pin_adc(0, 6, 3);
    ioe->pins[11] = create_pin_adc_or_pwm(0, 5, 4, 2, REG_PIOCON1);
    ioe->pins[12] = create_pin_adc(0, 7, 2);
    ioe->pins[13] = create_pin_adc(1, 7, 0);
}

// Low-level I2C functions
esp_err_t ioexpander_i2c_read8(ioexpander_t* ioe, uint8_t reg, uint8_t* data) {
    if (!ioe || !data) return ESP_ERR_INVALID_ARG;
    
    esp_err_t ret = i2c_master_write_read_device(
        ioe->i2c_port,
        ioe->i2c_address,
        &reg, 1,
        data, 1,
        pdMS_TO_TICKS(ioe->timeout_ms)
    );
    
    return ret;
}

esp_err_t ioexpander_i2c_write8(ioexpander_t* ioe, uint8_t reg, uint8_t data) {
    if (!ioe) return ESP_ERR_INVALID_ARG;
    
    uint8_t write_buf[2] = {reg, data};
    esp_err_t ret = i2c_master_write_to_device(
        ioe->i2c_port,
        ioe->i2c_address,
        write_buf, 2,
        pdMS_TO_TICKS(ioe->timeout_ms)
    );
    
    return ret;
}

// Bit manipulation functions
uint8_t ioexpander_get_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit) {
    uint8_t value;
    if (ioexpander_i2c_read8(ioe, reg, &value) != ESP_OK) {
        return 0;
    }
    return (value & (1 << bit)) ? 1 : 0;
}

void ioexpander_set_bits(ioexpander_t* ioe, uint8_t reg, uint8_t bits) {
    if (!ioe) return;
    
    // Check if this is a bit-addressed register
    bool is_bit_addressed = false;
    for (int i = 0; i < NUM_BIT_ADDRESSED_REGISTERS; i++) {
        if (BIT_ADDRESSED_REGS[i] == reg) {
            // Handle bit-addressed registers specially
            for (uint8_t bit = 0; bit < 8; bit++) {
                if (bits & (1 << bit)) {
                    ioexpander_i2c_write8(ioe, reg, 0b1000 | (bit & 0b111));
                }
            }
            is_bit_addressed = true;
            break;
        }
    }
    
    if (!is_bit_addressed) {
        // Normal register - read, modify, write
        uint8_t value;
        if (ioexpander_i2c_read8(ioe, reg, &value) == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(1)); // Small delay
            ioexpander_i2c_write8(ioe, reg, value | bits);
        }
    }
}

void ioexpander_set_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit) {
    ioexpander_set_bits(ioe, reg, (1 << bit));
}

void ioexpander_clr_bits(ioexpander_t* ioe, uint8_t reg, uint8_t bits) {
    if (!ioe) return;
    
    // Check if this is a bit-addressed register
    bool is_bit_addressed = false;
    for (int i = 0; i < NUM_BIT_ADDRESSED_REGISTERS; i++) {
        if (BIT_ADDRESSED_REGS[i] == reg) {
            // Handle bit-addressed registers specially
            for (uint8_t bit = 0; bit < 8; bit++) {
                if (bits & (1 << bit)) {
                    ioexpander_i2c_write8(ioe, reg, 0b0000 | (bit & 0b111));
                }
            }
            is_bit_addressed = true;
            break;
        }
    }
    
    if (!is_bit_addressed) {
        // Normal register - read, modify, write
        uint8_t value;
        if (ioexpander_i2c_read8(ioe, reg, &value) == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(1)); // Small delay
            ioexpander_i2c_write8(ioe, reg, value & ~bits);
        }
    }
}

void ioexpander_clr_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit) {
    ioexpander_clr_bits(ioe, reg, (1 << bit));
}

void ioexpander_change_bit(ioexpander_t* ioe, uint8_t reg, uint8_t bit, bool state) {
    if (state) {
        ioexpander_set_bit(ioe, reg, bit);
    } else {
        ioexpander_clr_bit(ioe, reg, bit);
    }
}

// Initialization functions
bool mics6814_ioexpander_init(ioexpander_t* ioe, i2c_port_t i2c_port, uint8_t address, 
                              uint32_t timeout_ms, int8_t interrupt_pin, bool debug) {
    if (!ioe) return false;
    
    memset(ioe, 0, sizeof(ioexpander_t));
    ioe->i2c_address = address;
    ioe->i2c_port = i2c_port;
    ioe->debug = debug;
    ioe->vref = 3.3f;
    ioe->timeout_ms = timeout_ms;
    ioe->interrupt_pin = interrupt_pin;
    
    // Initialize pin configuration table
    init_pin_table(ioe);
    
    return true;
}

bool mics6814_ioexpander_begin(ioexpander_t* ioe, bool skip_chip_id_check) {
    if (!ioe) return false;
    
    ESP_LOGI(TAG, "Initializing IOExpander at address 0x%02X", ioe->i2c_address);
    
    // TODO: Handle interrupt pin if specified
    if (ioe->interrupt_pin != -1) {
        ioexpander_enable_interrupt_out(ioe, false);
    }
    
    if (!skip_chip_id_check) {
        uint16_t chip_id = ioexpander_get_chip_id(ioe);
        if (chip_id != IOEXPANDER_CHIP_ID) {
            if (ioe->debug) {
                ESP_LOGE(TAG, "Chip ID invalid: 0x%04X expected: 0x%04X", chip_id, IOEXPANDER_CHIP_ID);
            }
            return false;
        }
        ESP_LOGI(TAG, "Chip ID verified: 0x%04X", chip_id);
    }
    
    ioe->initialized = true;
    return true;
}

// Chip information
uint16_t ioexpander_get_chip_id(ioexpander_t* ioe) {
    if (!ioe) return 0;
    
    uint8_t id_l, id_h;
    if (ioexpander_i2c_read8(ioe, REG_CHIP_ID_L, &id_l) != ESP_OK ||
        ioexpander_i2c_read8(ioe, REG_CHIP_ID_H, &id_h) != ESP_OK) {
        return 0;
    }
    
    return ((uint16_t)id_h << 8) | id_l;
}

void ioexpander_set_addr(ioexpander_t* ioe, uint8_t i2c_addr) {
    if (!ioe) return;
    
    ioexpander_set_bit(ioe, REG_CTRL, 4);
    ioexpander_i2c_write8(ioe, 0xfd, i2c_addr); // REG_ADDR
    ioe->i2c_address = i2c_addr;
    vTaskDelay(pdMS_TO_TICKS(250)); // Wait for address change
    ioexpander_clr_bit(ioe, REG_CTRL, 4);
}

// ADC reference voltage
float ioexpander_get_adc_vref(ioexpander_t* ioe) {
    return ioe ? ioe->vref : 0.0f;
}

void ioexpander_set_adc_vref(ioexpander_t* ioe, float vref) {
    if (ioe) {
        ioe->vref = vref;
    }
}

// Interrupt control
void ioexpander_enable_interrupt_out(ioexpander_t* ioe, bool pin_swap) {
    if (!ioe) return;
    ioexpander_set_bit(ioe, REG_INT, BIT_INT_OUT_EN);
    ioexpander_change_bit(ioe, REG_INT, BIT_INT_PIN_SWAP, pin_swap);
}

void ioexpander_disable_interrupt_out(ioexpander_t* ioe) {
    if (!ioe) return;
    ioexpander_clr_bit(ioe, REG_INT, BIT_INT_OUT_EN);
}

uint8_t ioexpander_get_interrupt_flag(ioexpander_t* ioe) {
    if (!ioe) return 0;
    // TODO: Handle interrupt pin reading if available
    return ioexpander_get_bit(ioe, REG_INT, BIT_INT_TRIGD);
}

void ioexpander_clear_interrupt_flag(ioexpander_t* ioe) {
    if (!ioe) return;
    ioexpander_clr_bit(ioe, REG_INT, BIT_INT_TRIGD);
}

bool ioexpander_set_pin_interrupt(ioexpander_t* ioe, uint8_t pin, bool enabled) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) return false;
    
    ioexpander_pin_t* io_pin = &ioe->pins[pin - 1];
    ioexpander_change_bit(ioe, io_pin->reg_int_mask_p, io_pin->pin, enabled);
    
    return true;
}

// PWM control
void ioexpander_pwm_load(ioexpander_t* ioe, bool wait_for_load) {
    if (!ioe) return;
    
    uint32_t start_time = xTaskGetTickCount();
    ioexpander_set_bit(ioe, REG_PWMCON0, 6); // Set LOAD bit
    
    if (wait_for_load) {
        while (ioexpander_pwm_loading(ioe)) {
            vTaskDelay(pdMS_TO_TICKS(1));
            if (xTaskGetTickCount() - start_time >= pdMS_TO_TICKS(ioe->timeout_ms)) {
                if (ioe->debug) {
                    ESP_LOGW(TAG, "Timed out waiting for PWM load!");
                }
                return;
            }
        }
    }
}

bool ioexpander_pwm_loading(ioexpander_t* ioe) {
    if (!ioe) return false;
    return ioexpander_get_bit(ioe, REG_PWMCON0, 6);
}

void ioexpander_pwm_clear(ioexpander_t* ioe, bool wait_for_clear) {
    if (!ioe) return;
    
    uint32_t start_time = xTaskGetTickCount();
    ioexpander_set_bit(ioe, REG_PWMCON0, 4); // Set CLRPWM bit
    
    if (wait_for_clear) {
        while (ioexpander_pwm_clearing(ioe)) {
            vTaskDelay(pdMS_TO_TICKS(1));
            if (xTaskGetTickCount() - start_time >= pdMS_TO_TICKS(ioe->timeout_ms)) {
                if (ioe->debug) {
                    ESP_LOGW(TAG, "Timed out waiting for PWM clear!");
                }
                return;
            }
        }
    }
}

bool ioexpander_pwm_clearing(ioexpander_t* ioe) {
    if (!ioe) return false;
    return ioexpander_get_bit(ioe, REG_PWMCON0, 4);
}

bool ioexpander_set_pwm_control(ioexpander_t* ioe, uint8_t divider) {
    if (!ioe) return false;
    
    uint8_t pwmdiv2;
    switch (divider) {
        case 1:   pwmdiv2 = 0b000; break;
        case 2:   pwmdiv2 = 0b001; break;
        case 4:   pwmdiv2 = 0b010; break;
        case 8:   pwmdiv2 = 0b011; break;
        case 16:  pwmdiv2 = 0b100; break;
        case 32:  pwmdiv2 = 0b101; break;
        case 64:  pwmdiv2 = 0b110; break;
        case 128: pwmdiv2 = 0b111; break;
        default:
            if (ioe->debug) {
                ESP_LOGE(TAG, "Invalid clock divider: %d", divider);
            }
            return false;
    }
    
    ioexpander_i2c_write8(ioe, REG_PWMCON1, pwmdiv2);
    return true;
}

void ioexpander_set_pwm_period(ioexpander_t* ioe, uint16_t value, bool load) {
    if (!ioe) return;
    
    value &= 0xFFFF;
    ioexpander_i2c_write8(ioe, REG_PWMPL, (uint8_t)(value & 0xFF));
    ioexpander_i2c_write8(ioe, REG_PWMPH, (uint8_t)(value >> 8));
    
    if (load) {
        ioexpander_pwm_load(ioe, true);
    }
}

// Helper function to check if pin mode is supported
static bool pin_mode_supported(ioexpander_pin_t* pin, uint8_t mode) {
    if ((pin->type & TYPE_PWM) && (mode == PIN_MODE_PWM)) {
        return true;
    }
    if ((pin->type & TYPE_ADC) && (mode == PIN_MODE_ADC)) {
        return true;
    }
    return true; // IO modes are always supported
}

// Pin control
uint8_t ioexpander_get_mode(ioexpander_t* ioe, uint8_t pin) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) return 0;
    return ioe->pins[pin - 1].mode;
}

void ioexpander_set_mode(ioexpander_t* ioe, uint8_t pin, uint8_t mode, 
                         bool schmitt_trigger, bool invert) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) {
        if (ioe && ioe->debug) {
            ESP_LOGE(TAG, "Pin should be in range 1-%d", IOEXPANDER_NUM_PINS);
        }
        return;
    }
    
    ioexpander_pin_t* io_pin = &ioe->pins[pin - 1];
    
    uint8_t gpio_mode = mode & 0b11;
    uint8_t io_type = (mode >> 2) & 0b11;
    uint8_t initial_state = mode >> 4;
    
    if (io_pin->mode == mode) {
        if (ioe->debug) {
            ESP_LOGI(TAG, "Mode already is %s", MODE_NAMES[io_type]);
        }
        return;
    }
    
    if ((io_type != TYPE_IO) && !pin_mode_supported(io_pin, mode)) {
        if (ioe->debug) {
            ESP_LOGE(TAG, "Pin %d does not support %s!", pin, MODE_NAMES[io_type]);
        }
        return;
    }
    
    io_pin->mode = mode;
    
    if (ioe->debug) {
        ESP_LOGI(TAG, "Setting pin %d to mode %s %s, state: %s", 
                pin, MODE_NAMES[io_type], GPIO_NAMES[gpio_mode], STATE_NAMES[initial_state]);
    }
    
    if (mode == PIN_MODE_PWM) {
        ioexpander_set_bit(ioe, io_pin->reg_io_pwm, io_pin->pwm_channel);
        ioexpander_change_bit(ioe, REG_PNP, io_pin->pwm_channel, invert);
        ioexpander_set_bit(ioe, REG_PWMCON0, 7); // Set PWMRUN bit
    } else {
        if (io_pin->type & TYPE_PWM) {
            ioexpander_clr_bit(ioe, io_pin->reg_io_pwm, io_pin->pwm_channel);
        }
    }
    
    // Configure GPIO mode registers
    uint8_t pm1, pm2;
    ioexpander_i2c_read8(ioe, io_pin->reg_m1, &pm1);
    ioexpander_i2c_read8(ioe, io_pin->reg_m2, &pm2);
    
    // Clear the pm1 and pm2 bits
    pm1 &= ~(1 << io_pin->pin);
    pm2 &= ~(1 << io_pin->pin);
    
    // Set the new pm1 and pm2 bits according to gpio_mode
    pm1 |= (gpio_mode >> 1) << io_pin->pin;
    pm2 |= (gpio_mode & 0b1) << io_pin->pin;
    
    ioexpander_i2c_write8(ioe, io_pin->reg_m1, pm1);
    ioexpander_i2c_write8(ioe, io_pin->reg_m2, pm2);
    
    // Set up Schmitt trigger mode on inputs
    if (mode == PIN_MODE_PU || mode == PIN_MODE_IN) {
        ioexpander_change_bit(ioe, io_pin->reg_ps, io_pin->pin, schmitt_trigger);
    }
    
    // 5th bit of mode encodes default output pin state
    ioexpander_i2c_write8(ioe, io_pin->reg_p, (initial_state << 3) | io_pin->pin);
}

int16_t ioexpander_input(ioexpander_t* ioe, uint8_t pin, uint32_t adc_timeout) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) {
        if (ioe && ioe->debug) {
            ESP_LOGE(TAG, "Pin should be in range 1-%d", IOEXPANDER_NUM_PINS);
        }
        return -1;
    }
    
    ioexpander_pin_t* io_pin = &ioe->pins[pin - 1];
    
    if (io_pin->mode == PIN_MODE_ADC) {
        if (ioe->debug) {
            ESP_LOGI(TAG, "Reading ADC from pin %d", pin);
        }
        
        // Configure ADC
        ioexpander_clr_bits(ioe, REG_ADCCON0, 0x0F);
        ioexpander_set_bits(ioe, REG_ADCCON0, io_pin->adc_channel);
        ioexpander_i2c_write8(ioe, REG_AINDIDS, 0);
        ioexpander_set_bit(ioe, REG_AINDIDS, io_pin->adc_channel);
        ioexpander_set_bit(ioe, REG_ADCCON1, 0);
        
        // Start conversion
        ioexpander_clr_bit(ioe, REG_ADCCON0, 7); // Clear ADCF
        ioexpander_set_bit(ioe, REG_ADCCON0, 6); // Set ADCS
        
        // Wait for conversion complete
        uint32_t start_time = xTaskGetTickCount();
        while (!ioexpander_get_bit(ioe, REG_ADCCON0, 7)) {
            vTaskDelay(pdMS_TO_TICKS(10));
            if (xTaskGetTickCount() - start_time >= pdMS_TO_TICKS(adc_timeout)) {
                if (ioe->debug) {
                    ESP_LOGW(TAG, "Timeout waiting for ADC conversion!");
                }
                return -1;
            }
        }
        
        // Read result
        uint8_t hi, lo;
        ioexpander_i2c_read8(ioe, REG_ADCRH, &hi);
        ioexpander_i2c_read8(ioe, REG_ADCRL, &lo);
        return ((uint16_t)hi << 4) | (lo & 0x0F);
    } else {
        if (ioe->debug) {
            ESP_LOGI(TAG, "Reading IO from pin %d", pin);
        }
        
        uint8_t pv = ioexpander_get_bit(ioe, io_pin->reg_p, io_pin->pin);
        return pv ? 1 : 0;
    }
}

float ioexpander_input_as_voltage(ioexpander_t* ioe, uint8_t pin, uint32_t adc_timeout) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) {
        if (ioe && ioe->debug) {
            ESP_LOGE(TAG, "Pin should be in range 1-%d", IOEXPANDER_NUM_PINS);
        }
        return -1.0f;
    }
    
    ioexpander_pin_t* io_pin = &ioe->pins[pin - 1];
    
    if (io_pin->mode == PIN_MODE_ADC) {
        int16_t adc_value = ioexpander_input(ioe, pin, adc_timeout);
        if (adc_value < 0) return -1.0f;
        
        return ((float)adc_value / 4095.0f) * ioe->vref;
    } else {
        uint8_t pv = ioexpander_get_bit(ioe, io_pin->reg_p, io_pin->pin);
        return pv ? ioe->vref : 0.0f;
    }
}

void ioexpander_output(ioexpander_t* ioe, uint8_t pin, uint16_t value, bool load) {
    if (!ioe || pin < 1 || pin > IOEXPANDER_NUM_PINS) {
        if (ioe && ioe->debug) {
            ESP_LOGE(TAG, "Pin should be in range 1-%d", IOEXPANDER_NUM_PINS);
        }
        return;
    }
    
    ioexpander_pin_t* io_pin = &ioe->pins[pin - 1];
    
    if (io_pin->mode == PIN_MODE_PWM) {
        if (ioe->debug) {
            ESP_LOGI(TAG, "Outputting PWM to pin: %d", pin);
        }
        
        ioexpander_i2c_write8(ioe, io_pin->reg_pwml, (uint8_t)(value & 0xFF));
        ioexpander_i2c_write8(ioe, io_pin->reg_pwmh, (uint8_t)(value >> 8));
        if (load) {
            ioexpander_pwm_load(ioe, true);
        }
    } else {
        if (value == 0) {
            if (ioe->debug) {
                ESP_LOGI(TAG, "Outputting LOW to pin: %d", pin);
            }
            ioexpander_clr_bit(ioe, io_pin->reg_p, io_pin->pin);
        } else {
            if (ioe->debug) {
                ESP_LOGI(TAG, "Outputting HIGH to pin: %d", pin);
            }
            ioexpander_set_bit(ioe, io_pin->reg_p, io_pin->pin);
        }
    }
}

// Rotary encoder functions (simplified implementation)
void ioexpander_setup_rotary_encoder(ioexpander_t* ioe, uint8_t channel, 
                                      uint8_t pin_a, uint8_t pin_b, uint8_t pin_c, 
                                      bool count_microsteps) {
    if (!ioe || channel < 1 || channel > 4) return;
    
    channel -= 1; // Convert to 0-based
    
    ioexpander_set_mode(ioe, pin_a, PIN_MODE_PU, true, false);
    ioexpander_set_mode(ioe, pin_b, PIN_MODE_PU, true, false);
    
    if (pin_c != 0) {
        ioexpander_set_mode(ioe, pin_c, PIN_MODE_OD, false, false);
        ioexpander_output(ioe, pin_c, 0, false);
    }
    
    ioexpander_i2c_write8(ioe, ENC_CFG[channel], pin_a | (pin_b << 4));
    ioexpander_change_bit(ioe, REG_ENC_EN, (channel * 2) + 1, count_microsteps);
    ioexpander_set_bit(ioe, REG_ENC_EN, channel * 2);
    
    // Reset internal encoder count to zero
    ioexpander_i2c_write8(ioe, ENC_COUNT[channel], 0x00);
}

int16_t ioexpander_read_rotary_encoder(ioexpander_t* ioe, uint8_t channel) {
    if (!ioe || channel < 1 || channel > 4) return 0;
    
    channel -= 1; // Convert to 0-based
    
    int16_t last = ioe->encoder_last[channel];
    uint8_t raw_value;
    ioexpander_i2c_read8(ioe, ENC_COUNT[channel], &raw_value);
    int16_t value = (int16_t)raw_value;
    
    if (value & 0x80) {
        value -= 256;
    }
    
    if (last > 64 && value < -64) {
        ioe->encoder_offset[channel] += 256;
    }
    if (last < -64 && value > 64) {
        ioe->encoder_offset[channel] -= 256;
    }
    
    ioe->encoder_last[channel] = value;
    
    return ioe->encoder_offset[channel] + value;
}

// Utility functions
void ioexpander_wait_for_flash(ioexpander_t* ioe) {
    if (!ioe) return;
    
    uint32_t start_time = xTaskGetTickCount();
    while (ioexpander_get_interrupt_flag(ioe)) {
        if (xTaskGetTickCount() - start_time > pdMS_TO_TICKS(ioe->timeout_ms)) {
            ESP_LOGW(TAG, "Timed out waiting for interrupt!");
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    start_time = xTaskGetTickCount();
    while (!ioexpander_get_interrupt_flag(ioe)) {
        if (xTaskGetTickCount() - start_time > pdMS_TO_TICKS(ioe->timeout_ms)) {
            ESP_LOGW(TAG, "Timed out waiting for interrupt!");
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
