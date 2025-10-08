/**
 * @file ISZ2510.h
 * @brief Driver for ISZ2510 1-axis gyroscope
 * 
 * Features:
 * - 1-axis MEMS gyroscope (Z-axis)
 * - Digital output via I2C
 * - Programmable full-scale ranges
 * - Low power consumption
 */

#ifndef ISZ2510_H
#define ISZ2510_H

#include <Arduino.h>
#include <Wire.h>

// I2C Address
#define ISZ2510_I2C_ADDR        0x68
#define ISZ2510_I2C_ADDR_ALT    0x69  // Alternative address

// Register Map (from ISZ-2510 datasheet)
#define ISZ2510_REG_SMPLRT_DIV  0x19  // Sample rate divider (Register 25)
#define ISZ2510_REG_CONFIG      0x1A  // Configuration (Register 26)
#define ISZ2510_REG_GYRO_CONFIG 0x1B  // Gyroscope Configuration (Register 27)
#define ISZ2510_REG_INT_PIN_CFG 0x37  // INT Pin Config (Register 55)
#define ISZ2510_REG_INT_ENABLE  0x38  // Interrupt Enable (Register 56)
#define ISZ2510_REG_INT_STATUS  0x3A  // Interrupt Status (Register 58)
#define ISZ2510_REG_TEMP_OUT_H  0x41  // Temperature output high byte (Register 65)
#define ISZ2510_REG_TEMP_OUT_L  0x42  // Temperature output low byte (Register 66)
#define ISZ2510_REG_GYRO_XOUT_H 0x43  // Gyro X output high byte (Register 67)
#define ISZ2510_REG_GYRO_XOUT_L 0x44  // Gyro X output low byte (Register 68)
#define ISZ2510_REG_GYRO_YOUT_H 0x45  // Gyro Y output high byte (Register 69)
#define ISZ2510_REG_GYRO_YOUT_L 0x46  // Gyro Y output low byte (Register 70)
#define ISZ2510_REG_GYRO_ZOUT_H 0x47  // Gyro Z output high byte (Register 71)
#define ISZ2510_REG_GYRO_ZOUT_L 0x48  // Gyro Z output low byte (Register 72)
#define ISZ2510_REG_USER_CTRL   0x6A  // User Control (Register 106)
#define ISZ2510_REG_PWR_MGMT_1  0x6B  // Power Management 1 (Register 107)
#define ISZ2510_REG_PWR_MGMT_2  0x6C  // Power Management 2 (Register 108)
#define ISZ2510_REG_WHO_AM_I    0x75  // Device ID register (Register 117)

// Device ID value (from datasheet - default 0x68)
#define ISZ2510_DEVICE_ID       0x68

// CONFIG Register Bits (0x1A / Register 26)
#define ISZ2510_DLPF_CFG_MASK   0x07  // Digital low pass filter config mask
#define ISZ2510_DLPF_250HZ      0x00  // 250 Hz bandwidth, 8 kHz Fs
#define ISZ2510_DLPF_184HZ      0x01  // 184 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_92HZ       0x02  // 92 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_41HZ       0x03  // 41 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_20HZ       0x04  // 20 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_10HZ       0x05  // 10 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_5HZ        0x06  // 5 Hz bandwidth, 1 kHz Fs
#define ISZ2510_DLPF_3600HZ     0x07  // 3600 Hz bandwidth, 8 kHz Fs

// GYRO_CONFIG Register Bits (0x1B / Register 27)
#define ISZ2510_XG_ST           0x80  // X Gyro Self-Test
#define ISZ2510_YG_ST           0x40  // Y Gyro Self-Test
#define ISZ2510_ZG_ST           0x20  // Z Gyro Self-Test
#define ISZ2510_FS_SEL_MASK     0x18  // Full scale selection mask (bits 4:3)
#define ISZ2510_FS_SEL_250      0x00  // ±250 °/s (FS_SEL = 0)
#define ISZ2510_FS_SEL_500      0x08  // ±500 °/s (FS_SEL = 1)
#define ISZ2510_FS_SEL_1000     0x10  // ±1000 °/s (FS_SEL = 2)
#define ISZ2510_FS_SEL_2000     0x18  // ±2000 °/s (FS_SEL = 3)
#define ISZ2510_FCHOICE_B_MASK  0x03  // FCHOICE_B bits (bits 1:0)

// Power Management 1 Register Bits (0x6B / Register 107)
#define ISZ2510_PWR_DEVICE_RESET 0x80  // Device reset
#define ISZ2510_PWR_SLEEP       0x40  // Sleep mode
#define ISZ2510_PWR_TEMP_DIS    0x08  // Disable temperature sensor
#define ISZ2510_PWR_CLKSEL_MASK 0x07  // Clock selection mask
#define ISZ2510_PWR_CLKSEL_INT  0x00  // Internal 20MHz oscillator
#define ISZ2510_PWR_CLKSEL_PLL  0x01  // PLL (default, best performance)

// Power Management 2 Register Bits (0x6C / Register 108)
#define ISZ2510_PWR_STBY_XG     0x04  // Standby X gyro
#define ISZ2510_PWR_STBY_YG     0x02  // Standby Y gyro
#define ISZ2510_PWR_STBY_ZG     0x01  // Standby Z gyro

// Sensitivity values (LSB per °/s)
#define ISZ2510_SENSITIVITY_250DPS  131.0f   // ±250 °/s: 131 LSB/(°/s)
#define ISZ2510_SENSITIVITY_500DPS  65.5f    // ±500 °/s: 65.5 LSB/(°/s)
#define ISZ2510_SENSITIVITY_1000DPS 32.8f    // ±1000 °/s: 32.8 LSB/(°/s)
#define ISZ2510_SENSITIVITY_2000DPS 16.4f    // ±2000 °/s: 16.4 LSB/(°/s)

// Temperature sensitivity
#define ISZ2510_TEMP_SENSITIVITY 280.0f
#define ISZ2510_TEMP_OFFSET      13200.0f

// Full scale range options
typedef enum {
    ISZ2510_RANGE_250DPS = 0,   // ±250 °/s
    ISZ2510_RANGE_500DPS,       // ±500 °/s
    ISZ2510_RANGE_1000DPS,      // ±1000 °/s
    ISZ2510_RANGE_2000DPS       // ±2000 °/s
} isz2510_range_t;

// Digital low pass filter options
typedef enum {
    ISZ2510_DLPF_250HZ_BW = 0,
    ISZ2510_DLPF_184HZ_BW,
    ISZ2510_DLPF_92HZ_BW,
    ISZ2510_DLPF_41HZ_BW,
    ISZ2510_DLPF_20HZ_BW,
    ISZ2510_DLPF_10HZ_BW,
    ISZ2510_DLPF_5HZ_BW,
    ISZ2510_DLPF_3600HZ_BW
} isz2510_dlpf_t;

// Gyroscope data structure
typedef struct {
    float z;  // Z-axis angular velocity in °/s
} isz2510_gyro_t;

// Raw data structure
typedef struct {
    int16_t z;  // Z-axis raw data
} isz2510_raw_t;

class ISZ2510 {
public:
    /**
     * @brief Constructor
     * @param address I2C address (default: 0x68)
     */
    ISZ2510(uint8_t address = ISZ2510_I2C_ADDR);
    
    /**
     * @brief Initialize the sensor
     * @return true if successful, false otherwise
     */
    bool begin();
    
    /**
     * @brief Check if sensor is connected and responding
     * @return true if connected, false otherwise
     */
    bool isConnected();
    
    /**
     * @brief Read device ID
     * @return Device ID value
     */
    uint8_t getDeviceID();
    
    /**
     * @brief Set full scale range
     * @param range Full scale range
     * @return true if successful, false otherwise
     */
    bool setRange(isz2510_range_t range);
    
    /**
     * @brief Get current full scale range
     * @return Current range setting
     */
    isz2510_range_t getRange();
    
    /**
     * @brief Set digital low pass filter
     * @param dlpf DLPF setting
     * @return true if successful, false otherwise
     */
    bool setDLPF(isz2510_dlpf_t dlpf);
    
    /**
     * @brief Set sample rate divider
     * @param divider Sample rate divider (0-255)
     * Sample Rate = 8kHz / (1 + divider) when DLPF is enabled
     * Sample Rate = 1kHz / (1 + divider) when DLPF is disabled
     * @return true if successful, false otherwise
     */
    bool setSampleRateDivider(uint8_t divider);
    
    /**
     * @brief Read raw gyroscope data
     * @param raw Pointer to raw data structure
     * @return true if successful, false otherwise
     */
    bool readRaw(isz2510_raw_t* raw);
    
    /**
     * @brief Read gyroscope data in °/s
     * @param gyro Pointer to gyroscope data structure
     * @return true if successful, false otherwise
     */
    bool readGyro(isz2510_gyro_t* gyro);
    
    /**
     * @brief Read gyroscope data in °/s (single value)
     * @param z Pointer to Z-axis value
     * @return true if successful, false otherwise
     */
    bool readGyro(float* z);
    
    /**
     * @brief Read temperature
     * @return Temperature in degrees Celsius
     */
    float readTemperature();
    
    /**
     * @brief Software reset
     * @return true if successful, false otherwise
     */
    bool reset();
    
    /**
     * @brief Set sleep mode
     * @param sleep true to enable sleep, false to wake up
     * @return true if successful, false otherwise
     */
    bool setSleep(bool sleep);
    
    /**
     * @brief Calibrate gyroscope (calculate zero offset)
     * @param samples Number of samples to average (default: 100)
     * @return true if successful, false otherwise
     */
    bool calibrate(uint16_t samples = 100);
    
    /**
     * @brief Get the calibration offset
     * @return Calibration offset value
     */
    float getOffset();
    
    /**
     * @brief Set the calibration offset manually
     * @param offset Offset value in °/s
     */
    void setOffset(float offset);

private:
    uint8_t _address;
    isz2510_range_t _range;
    float _sensitivity;
    float _offset;
    
    /**
     * @brief Write a byte to a register
     * @param reg Register address
     * @param value Value to write
     * @return true if successful, false otherwise
     */
    bool writeRegister(uint8_t reg, uint8_t value);
    
    /**
     * @brief Read a byte from a register
     * @param reg Register address
     * @param value Pointer to store the read value
     * @return true if successful, false otherwise
     */
    bool readRegister(uint8_t reg, uint8_t* value);
    
    /**
     * @brief Read multiple bytes from registers
     * @param reg Starting register address
     * @param buffer Buffer to store read data
     * @param length Number of bytes to read
     * @return true if successful, false otherwise
     */
    bool readRegisters(uint8_t reg, uint8_t* buffer, uint8_t length);
    
    /**
     * @brief Update sensitivity based on current range
     */
    void updateSensitivity();
};

#endif // ISZ2510_H

