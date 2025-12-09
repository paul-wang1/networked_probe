#include "temp_i2c.h"

/* Set up the I2C Connection for Temp Reading */
void i2c_temp_init(i2c_master_dev_handle_t *dev_handle) {
    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port   = I2C_NUM_0, // pick default port
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true, 
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_mst_config, &bus_handle));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = 0x48, // Address of temp IC when ADD0 is grounded
        .scl_speed_hz    = 100000, // 100kHz
    };
    // Use the dev_handle passed in since we need it to read/write to the temp IC
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, dev_handle));

    // Original code for reading from continuous^^:
    // i2c_master_dev_handle_t dev_handle;
    // ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &dev_handle));
}

/* Configure the temp sensor to be in oneshot mode */
void set_oneshot_mode(i2c_master_dev_handle_t *dev_handle) {
    // Set up the write buffer needed to put sensor into shutdown mode.
    uint8_t write_buffer[3];
    write_buffer[0] = CONFIG_ADDR;
    write_buffer[1] = DEFAULT_RES | SHUTDOWN_EN;
    write_buffer[2] = 0x00; // It wants two bytes for config register
    
    // Send over i2c
    esp_err_t i2c_error = i2c_master_transmit(*dev_handle, 
                                              write_buffer, 
                                              sizeof(write_buffer), 
                                              10); //ms before timeout
    if (i2c_error != ESP_OK) {
        printf("I2C write failure: %s\n", esp_err_to_name(i2c_error));
    }
}
    
/* Read from oneshot and return its current temperature */
float read_oneshot(i2c_master_dev_handle_t *dev_handle) {
    // Similar to the one for set-up except we set the oneshot bit = 1
    uint8_t write_buffer[3];
    write_buffer[0] = CONFIG_ADDR;
    write_buffer[1] = ONESHOT_EN | DEFAULT_RES | SHUTDOWN_EN;
    write_buffer[2] = 0x00; // It wants two bytes for config register

    // Send oneshot request over i2c and get a reading back
    esp_err_t i2c_error = i2c_master_transmit(*dev_handle, 
                                              write_buffer, 
                                              sizeof(write_buffer), 
                                              10); //ms before timeout
    if (i2c_error != ESP_OK) {
        printf("I2C oneshot request failure: %s\n", esp_err_to_name(i2c_error));
    }

    // Measurement takes 26ms, we wait 30 just to be safe
    vTaskDelay(pdMS_TO_TICKS(30));

    // Set pointer register back to the one for reading
    write_buffer[0] = READ_ADDR;
    i2c_error = i2c_master_transmit(*dev_handle, 
                                    write_buffer, 
                                    1,   // only do the first byte
                                    10); // ms before timeout
    if (i2c_error != ESP_OK) {
        printf("I2C pointer change failure: %s\n", esp_err_to_name(i2c_error));
    }
    
    // Read from the sensor
    uint8_t read_buffer[2] = {0};
    i2c_error = i2c_master_receive(*dev_handle, 
                                   read_buffer, 
                                   sizeof(read_buffer),
                                   10); // ms before timeout
    if (i2c_error != ESP_OK) {
        printf("I2C read failure: %s\n", esp_err_to_name(i2c_error));
    }

    // Format reading from the IC according to datasheet
    int16_t raw_reading = 0;
    raw_reading = read_buffer[0] << 4;                 // Ignore bottom 4 bits
    raw_reading = raw_reading | (read_buffer[1] >> 4); // Combine both bytes we read in

    // Quick check for negative number. If the raw reading's most significant bit
    // is 1, then we have a negative value and need to extend the sign bit in order
    // for the final float multiplication to interpret this as a negative value
    if (raw_reading & 0x800) { 
        raw_reading = raw_reading | 0xF000; // Make the most significant 4 bits into 1
    }

    return 0.0625 * raw_reading; // Convert reading to Celsius and return
}