/**
 * @file MXC4005XC_v2.h
 * @brief Minimal MXC4005XC driver - strictly following datasheet
 * 
 * DATASHEET REFERENCE: MEMSIC MXC400xXC Datasheet Rev.B (2015/04/24)
 * 
 * This is a complete rewrite following ONLY documented behavior.
 * No assumptions. Every register operation is cross-referenced with datasheet.
 */

#ifndef MXC4005XC_V2_H
#define MXC4005XC_V2_H

#include <Arduino.h>
#include <Wire.h>

// ============================================================================
// I2C ADDRESS - Datasheet Page 3, Table "Address code"
// ============================================================================
#define MXC4005XC_I2C_ADDR_0    0x10  // Address code 0
#define MXC4005XC_I2C_ADDR_1    0x11  // Address code 1
#define MXC4005XC_I2C_ADDR_2    0x12  // Address code 2
#define MXC4005XC_I2C_ADDR_3    0x13  // Address code 3
#define MXC4005XC_I2C_ADDR_4    0x14  // Address code 4
#define MXC4005XC_I2C_ADDR_5    0x15  // Address code 5 (most common)
#define MXC4005XC_I2C_ADDR_6    0x16  // Address code 6
#define MXC4005XC_I2C_ADDR_7    0x17  // Address code 7

// ============================================================================
// REGISTER MAP - Datasheet Page 8-13
// ============================================================================

// Read-Only / Write-Only registers at same address
#define MXC4005XC_REG_INT_SRC0      0x00  // RO: Interrupt source 0
#define MXC4005XC_REG_INT_CLR0      0x00  // WO: Interrupt clear 0
#define MXC4005XC_REG_INT_SRC1      0x01  // RO: Interrupt source 1
#define MXC4005XC_REG_INT_CLR1      0x01  // WO: Interrupt clear 1

#define MXC4005XC_REG_STATUS        0x02  // RO: Status
#define MXC4005XC_REG_XOUT_UPPER    0x03  // RO: X-axis upper byte
#define MXC4005XC_REG_XOUT_LOWER    0x04  // RO: X-axis lower byte
#define MXC4005XC_REG_YOUT_UPPER    0x05  // RO: Y-axis upper byte
#define MXC4005XC_REG_YOUT_LOWER    0x06  // RO: Y-axis lower byte
#define MXC4005XC_REG_ZOUT_UPPER    0x07  // RO: Z-axis upper byte
#define MXC4005XC_REG_ZOUT_LOWER    0x08  // RO: Z-axis lower byte
#define MXC4005XC_REG_TOUT          0x09  // RO: Temperature

#define MXC4005XC_REG_INT_MASK0     0x0A  // WO: Interrupt mask 0
#define MXC4005XC_REG_INT_MASK1     0x0B  // WO: Interrupt mask 1
#define MXC4005XC_REG_DETECTION     0x0C  // RW: Detection config
#define MXC4005XC_REG_CONTROL       0x0D  // RW: Control
#define MXC4005XC_REG_DEVICE_ID     0x0E  // RO: Device ID (0x02)
#define MXC4005XC_REG_WHO_AM_I      0x0F  // RO: Version code

// ============================================================================
// STATUS REGISTER (0x02) - Datasheet Page 10, Table 11
// ============================================================================
#define MXC4005XC_STATUS_ORD        0x10  // Bit 4: OTP Read Done
#define MXC4005XC_STATUS_ORIZ_MASK  0x0C  // Bits 3-2: Z orientation
#define MXC4005XC_STATUS_ORIXY_MASK 0x03  // Bits 1-0: XY orientation

// ============================================================================
// DETECTION REGISTER (0x0C) - Datasheet Page 12, Table 21
// ============================================================================
// D7    D6       D5       D4       D3      D2      D1      D0
// SHM   SHTH[2]  SHTH[1]  SHTH[0]  SHC[1]  SHC[0]  ORC[1]  ORC[0]

#define MXC4005XC_DET_SHM           0x80  // Bit 7: Shake Mode
#define MXC4005XC_DET_SHTH_MASK     0x70  // Bits 6-4: Shake Threshold
#define MXC4005XC_DET_SHC_MASK      0x0C  // Bits 3-2: Shake Count
#define MXC4005XC_DET_ORC_MASK      0x03  // Bits 1-0: Orientation Count

// Shake threshold values (0.25g per LSB)
#define MXC4005XC_DET_SHTH_0_25G    0x00  // 0.25g
#define MXC4005XC_DET_SHTH_0_50G    0x10  // 0.50g
#define MXC4005XC_DET_SHTH_0_75G    0x20  // 0.75g
#define MXC4005XC_DET_SHTH_1_00G    0x30  // 1.00g
#define MXC4005XC_DET_SHTH_1_25G    0x40  // 1.25g
#define MXC4005XC_DET_SHTH_1_50G    0x50  // 1.50g
#define MXC4005XC_DET_SHTH_1_75G    0x60  // 1.75g
#define MXC4005XC_DET_SHTH_2_00G    0x70  // 2.00g

// ============================================================================
// CONTROL REGISTER (0x0D) - Datasheet Page 12, Table 22
// ============================================================================
// D7    D6      D5      D4      D3   D2   D1   D0
// -     FSR[1]  FSR[0]  Cksel   -    -    0    PD

#define MXC4005XC_CTRL_FSR_MASK     0x60  // Bits 6-5: Full Scale Range
#define MXC4005XC_CTRL_FSR_2G       0x00  // ±2g
#define MXC4005XC_CTRL_FSR_4G       0x20  // ±4g
#define MXC4005XC_CTRL_FSR_8G       0x40  // ±8g
#define MXC4005XC_CTRL_CKSEL        0x10  // Bit 4: Clock Select (MUST BE 0!)
#define MXC4005XC_CTRL_PD           0x01  // Bit 0: Power Down

// ============================================================================
// CONSTANTS - Datasheet Page 2, Table 1
// ============================================================================
#define MXC4005XC_DEVICE_ID_VALUE   0x02  // Expected Device ID

// Sensitivity values (LSB/g) - Datasheet Page 2, Table 1
#define MXC4005XC_SENSITIVITY_2G    1024.0f  // ±2g: 1024 LSB/g
#define MXC4005XC_SENSITIVITY_4G    512.0f   // ±4g: 512 LSB/g
#define MXC4005XC_SENSITIVITY_8G    256.0f   // ±8g: 256 LSB/g

// Temperature - Datasheet Page 11
// Nominal value: 0 at 25°C, Sensitivity: 0.586°C/LSB
#define MXC4005XC_TEMP_OFFSET       25.0f
#define MXC4005XC_TEMP_SENSITIVITY  0.586f

// ============================================================================
// DATA STRUCTURES
// ============================================================================

typedef struct {
    int16_t x;  // X-axis raw 12-bit signed (-2048 to +2047)
    int16_t y;  // Y-axis raw 12-bit signed
    int16_t z;  // Z-axis raw 12-bit signed
} mxc4005xc_raw_data_t;

typedef struct {
    float x;    // X-axis acceleration in g
    float y;    // Y-axis acceleration in g
    float z;    // Z-axis acceleration in g
} mxc4005xc_accel_data_t;

typedef enum {
    MXC4005XC_RANGE_2G = 0,
    MXC4005XC_RANGE_4G = 1,
    MXC4005XC_RANGE_8G = 2
} mxc4005xc_range_t;

// ============================================================================
// CLASS DEFINITION
// ============================================================================

class MXC4005XC_v2 {
public:
    /**
     * @brief Constructor
     * @param i2c_address I2C address (default 0x15)
     */
    MXC4005XC_v2(uint8_t i2c_address = MXC4005XC_I2C_ADDR_5);
    
    /**
     * @brief Initialize sensor - follows datasheet power-up sequence
     * @return true if successful, false if sensor not responding or OTP failed
     */
    bool begin();
    
    /**
     * @brief Check if sensor responds on I2C bus
     * @return true if ACK received, false otherwise
     */
    bool isConnected();
    
    /**
     * @brief Read Device ID register (0x0E)
     * @return Device ID (should be 0x02)
     */
    uint8_t readDeviceID();
    
    /**
     * @brief Read Who Am I register (0x0F) - factory version code
     * @return Version code
     */
    uint8_t readWhoAmI();
    
    /**
     * @brief Check if OTP calibration memory has been loaded
     * @return true if ORD bit is set, false otherwise
     */
    bool isOTPLoaded();
    
    /**
     * @brief Read raw 12-bit acceleration data
     * @param data Pointer to structure to store raw values
     * @return true if successful
     */
    bool readRaw(mxc4005xc_raw_data_t* data);
    
    /**
     * @brief Read acceleration in g
     * @param data Pointer to structure to store acceleration values
     * @return true if successful
     */
    bool readAcceleration(mxc4005xc_accel_data_t* data);
    
    /**
     * @brief Read temperature
     * @return Temperature in Celsius
     */
    float readTemperature();
    
    /**
     * @brief Set measurement range (FSR)
     * @param range Desired range (2g, 4g, or 8g)
     * @return true if successful
     */
    bool setRange(mxc4005xc_range_t range);
    
    /**
     * @brief Get current range setting
     * @return Current range
     */
    mxc4005xc_range_t getRange();
    
    /**
     * @brief Enter power-down mode (PD=1) or normal mode (PD=0)
     * @param power_down true for power-down, false for normal
     * @return true if successful
     */
    bool setPowerMode(bool power_down);
    
    /**
     * @brief Read STATUS register (0x02)
     * @return Status register value
     */
    uint8_t readStatus();
    
    /**
     * @brief Read CONTROL register (0x0D)
     * @return Control register value
     */
    uint8_t readControl();
    
    /**
     * @brief Read DETECTION register (0x0C)
     * @return Detection register value
     */
    uint8_t readDetection();

private:
    uint8_t _i2c_address;
    mxc4005xc_range_t _range;
    float _sensitivity;
    
    /**
     * @brief Write single byte to register
     * @param reg Register address
     * @param value Value to write
     * @return true if ACK received
     */
    bool writeRegister(uint8_t reg, uint8_t value);
    
    /**
     * @brief Read single byte from register
     * @param reg Register address
     * @param value Pointer to store read value
     * @return true if successful
     */
    bool readRegister(uint8_t reg, uint8_t* value);
    
    /**
     * @brief Read multiple bytes from sequential registers
     * @param reg Starting register address
     * @param buffer Buffer to store read data
     * @param length Number of bytes to read
     * @return true if successful
     */
    bool readRegisters(uint8_t reg, uint8_t* buffer, uint8_t length);
    
    /**
     * @brief Update sensitivity based on current range
     */
    void updateSensitivity();
};

#endif // MXC4005XC_V2_H

