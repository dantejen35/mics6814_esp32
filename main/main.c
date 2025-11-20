#include <stdio.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/i2c.h"
#include "TCA9554PWR.h"
#include "PCF85063.h"
#include "QMI8658.h"
#include "ST7701S.h"
#include "CST820.h"
#include "SD_MMC.h"
#include "LVGL_Driver.h"
#include "LVGL_Example.h"
#include "Wireless.h"
#include "MiCS6814-I2C.h"

void Driver_Loop(void *parameter)
{
    while(1)
    {
        QMI8658_Loop();
        RTC_Loop();
        BAT_Get_Volts();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelete(NULL);
}
void Driver_Init(void)
{
    Flash_Searching();
    BAT_Init();
    I2C_Init();
    PCF85063_Init();
    QMI8658_Init();
    EXIO_Init();                    // Example Initialize EXIO
    xTaskCreatePinnedToCore(
        Driver_Loop, 
        "Other Driver task",
        4096, 
        NULL, 
        3, 
        NULL, 
        0);
}

void i2c_scan(void)
{
    printf("Scanning I2C bus...\n");
    for (uint8_t address = 1; address < 127; address++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (address << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 100 / portTICK_PERIOD_MS);
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            printf("Found device at address 0x%02X\n", address);
        }
    }
    printf("I2C scan completed.\n");

}

// Global variables (like ReadGases.ino)
mics6814_sensor_t sensor;
bool sensor_connected;

void MICS6814_Task(void *parameter)
{
    // Wait longer for other I2C devices to fully stabilize
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    ESP_LOGI("MICS6814_TASK", "Starting gas sensor readings...");
    
    if (sensor_connected) {
        // Print header for live values (like ReadGases.ino)
        ESP_LOGI("MICS6814_TASK", "Current concentrations:");
        ESP_LOGI("MICS6814_TASK", "CO\tNO2\tNH3\tC3H8\tC4H10\tCH4\tH2\tC2H5OH");
    }
    
    while(1)
    {
        if (sensor_connected) {
            // Read all gas sensor values using the readAll function (like Arduino example)
            mics6814_reading_t reading = mics6814_read_all(&sensor);
            
            ESP_LOGI("MICS6814_TASK", "Raw readings - Red: %.2f, NH3: %.2f, Ox: %.2f, Ref: %.2f", 
                     reading.reducing, reading.nh3, reading.oxidising, reading.ref);
            
            // Also get raw resistance values for debugging
            uint16_t nh3_raw = mics6814_get_resistance_nh3(&sensor);
            uint16_t red_raw = mics6814_get_resistance_red(&sensor);
            uint16_t ox_raw = mics6814_get_resistance_ox(&sensor);
            
            ESP_LOGI("MICS6814_TASK", "RAW ADC values: NH3=%u, RED=%u, OX=%u", 
                     nh3_raw, red_raw, ox_raw);
            
            // Print live gas concentration values (exactly like ReadGases.ino loop())
            float co = mics6814_measure_co(&sensor);
            float no2 = mics6814_measure_no2(&sensor);
            float nh3 = mics6814_measure_nh3(&sensor);
            float c3h8 = mics6814_measure_c3h8(&sensor);
            float c4h10 = mics6814_measure_c4h10(&sensor);
            float ch4 = mics6814_measure_ch4(&sensor);
            float h2 = mics6814_measure_h2(&sensor);
            float c2h5oh = mics6814_measure_c2h5oh(&sensor);
            
            ESP_LOGI("MICS6814_TASK", "Gas ppm: %.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f", 
                     co, no2, nh3, c3h8, c4h10, ch4, h2, c2h5oh);
                     
            // Special focus on butane (lighter gas)
            if (c4h10 > 0.5f) {
                ESP_LOGW("MICS6814_TASK", "🔥 BUTANE DETECTED: %.2f ppm!", c4h10);
            }
        }
        
        // Wait a small amount of time (like ReadGases.ino delay(1000))
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
    vTaskDelete(NULL);
}

void app_main(void)
{   
    Wireless_Init();
    Driver_Init();
    LCD_Init();
    
    // Touch initialization - TEMPORARILY DISABLED for gas sensor testing
    ESP_LOGI("MAIN", "Touch controller disabled for gas sensor testing");
    // Touch_Init();
    
    SD_Init();
    LVGL_Init();
    
    // Initialize MICS6814 Gas Sensor (like Arduino GasBreakout.c example)
    ESP_LOGI("MAIN", "=== MICS6814 Gas Sensor Setup ===");
    
    // Connect to sensor using default I2C address (0x19)
    // This is equivalent to the Arduino example: gas.initialise()
    sensor_connected = mics6814_begin(&sensor);
    
    if (sensor_connected == true) {
        // Print status message (like Arduino example)
        ESP_LOGI("MAIN", "MICS6814 - Initialised");
        ESP_LOGI("MAIN", "Connected to MiCS-6814 sensor");
        
        // Turn heater element on (equivalent to gas.setHeater(true) in Arduino)
        mics6814_power_on(&sensor);
        
        // Wait for sensor to warm up (V1 sensors need more time)
        ESP_LOGI("MAIN", "Warming up MiCS6814 sensor (30 seconds)...");
        vTaskDelay(pdMS_TO_TICKS(30000));
        ESP_LOGI("MAIN", "Sensor warm-up complete");
        
        // Create task to continuously read gas sensor (equivalent to Arduino loop())
        xTaskCreatePinnedToCore(
            MICS6814_Task, 
            "MICS6814 Gas Sensor",
            4096, 
            NULL,
            1,  // Lower priority to avoid interfering with other I2C devices
            NULL, 
            0);
    } else {
        // Print error message on failed connection (like Arduino example)
        ESP_LOGE("MAIN", "MICS6814 - Not Initialised");
        ESP_LOGE("MAIN", "Couldn't connect to MiCS-6814 sensor");
        sensor_connected = false;
    }

/********************* Demo *********************/
    //Lvgl_Example1();

    lv_demo_widgets();
    // lv_demo_keypad_encoder();
    // lv_demo_benchmark();
    // lv_demo_stress();
    //lv_demo_music();

    while (1) {
        // raise the task priority of LVGL and/or reduce the handler period can improve the performance
        vTaskDelay(pdMS_TO_TICKS(10));
        // The task running lv_timer_handler should have lower priority than that running `lv_tick_inc`
        lv_timer_handler();
    }
}
