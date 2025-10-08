/**
 * @file MMC5633NJL.h
 * @brief Driver for MMC5633NJL 3-axis magnetometer
 * 
 * Features:
 * - 3-axis AMR (Anisotropic Magneto-Resistive) magnetic sensor
 * - Full-scale range: ±30 Gauss
 * - 20-bit resolution (18-bit typical operation)
 * - 0.0625 mG per LSB resolution in 20-bit mode
 * - I2C interface
 * - Operating voltage: 1.62V - 3.6V
 * - Built-in SET/RESET function for degaussing
 */

#ifndef MMC5633NJL_H
#define MMC5633NJL_H

#include <Arduino.h>
#include <Wire.h>

// I2C Address
#define MMC5633NJL_I2C_ADDR 0x30

// Register Map (from datasheet page 14)
#define MMC5633NJL_REG_XOUT0        0x00  // X-axis output data [19:12]
#define MMC5633NJL_REG_XOUT1        0x01  // X-axis output data [11:4]
#define MMC5633NJL_REG_YOUT0        0x02  // Y-axis output data [19:12]
#define MMC5633NJL_REG_YOUT1        0x03  // Y-axis output data [11:4]
#define MMC5633NJL_REG_ZOUT0        0x04  // Z-axis output data [19:12]
#define MMC5633NJL_REG_ZOUT1        0x05  // Z-axis output data [11:4]
#define MMC5633NJL_REG_XOUT2        0x06  // X-axis output data [3:0] only
#define MMC5633NJL_REG_YOUT2        0x07  // Y-axis output data [3:0] only
#define MMC5633NJL_REG_ZOUT2        0x08  // Z-axis output data [3:0] only
#define MMC5633NJL_REG_TOUT         0x09  // Temperature output
#define MMC5633NJL_REG_STATUS1      0x18  // Status register 1
#define MMC5633NJL_REG_STATUS0      0x19  // Status register 0
#define MMC5633NJL_REG_ODR          0x1A  // Output data rate
#define MMC5633NJL_REG_CTRL0        0x1B  // Control register 0
#define MMC5633NJL_REG_CTRL1        0x1C  // Control register 1
#define MMC5633NJL_REG_CTRL2        0x1D  // Control register 2
#define MMC5633NJL_REG_ST_X_TH      0x0D  // Self-test X threshold
#define MMC5633NJL_REG_ST_Y_TH      0x0E  // Self-test Y threshold
#define MMC5633NJL_REG_ST_Z_TH      0x0F  // Self-test Z threshold
#define MMC5633NJL_REG_ST_X         0x10  // Self-test X value
#define MMC5633NJL_REG_ST_Y         0x11  // Self-test Y value
#define MMC5633NJL_REG_ST_Z         0x12  // Self-test Z value
#define MMC5633NJL_REG_PRODUCTID    0x39  // Product ID register

// Product ID
#define MMC5633NJL_PRODUCT_ID       0x10

// Control Register 0 Bits (0x0A)
#define MMC5633NJL_CTRL0_TM_M       0x01  // Take measurement (TM_M)
#define MMC5633NJL_CTRL0_TM_T       0x02  // Take temperature (TM_T)
#define MMC5633NJL_CTRL0_START_MDT  0x04  // Start motion detection
#define MMC5633NJL_CTRL0_SET        0x08  // SET operation
#define MMC5633NJL_CTRL0_RESET      0x10  // RESET operation
#define MMC5633NJL_CTRL0_AUTO_SR_EN 0x20  // Auto SET/RESET enable
#define MMC5633NJL_CTRL0_AUTO_ST_EN 0x40  // Auto self-test enable
#define MMC5633NJL_CTRL0_CMM_FREQ_EN 0x80 // Continuous mode frequency enable

// Control Register 1 Bits (0x0B)
#define MMC5633NJL_CTRL1_BW_MASK    0x03  // Bandwidth mask
#define MMC5633NJL_CTRL1_BW_100HZ   0x00  // 100 Hz bandwidth
#define MMC5633NJL_CTRL1_BW_200HZ   0x01  // 200 Hz bandwidth
#define MMC5633NJL_CTRL1_BW_400HZ   0x02  // 400 Hz bandwidth
#define MMC5633NJL_CTRL1_BW_800HZ   0x03  // 800 Hz bandwidth
#define MMC5633NJL_CTRL1_X_INHIBIT  0x04  // X-axis inhibit
#define MMC5633NJL_CTRL1_YZ_INHIBIT 0x08  // YZ-axes inhibit (actually Y and Z individual bits)
#define MMC5633NJL_CTRL1_ST_ENP     0x20  // Self-test positive
#define MMC5633NJL_CTRL1_ST_ENM     0x40  // Self-test negative
#define MMC5633NJL_CTRL1_SW_RST     0x80  // Software reset

// Control Register 2 Bits (0x0C)
#define MMC5633NJL_CTRL2_PRD_SET_MASK   0x07  // Periodic SET mask
#define MMC5633NJL_CTRL2_EN_PRD_SET     0x08  // Enable periodic SET
#define MMC5633NJL_CTRL2_CMM_EN         0x10  // Continuous mode enable
#define MMC5633NJL_CTRL2_INT_MDT_EN     0x20  // Interrupt motion detection enable
#define MMC5633NJL_CTRL2_INT_MEAS_DONE_EN 0x40 // Interrupt measurement done enable
#define MMC5633NJL_CTRL2_HPOWER         0x80  // High power mode

// Status Register 1 Bits (0x08)
#define MMC5633NJL_STATUS1_MEAS_M_DONE  0x01  // Measurement done
#define MMC5633NJL_STATUS1_MEAS_T_DONE  0x02  // Temperature measurement done
#define MMC5633NJL_STATUS1_MDT_FLAG     0x04  // Motion detection flag
#define MMC5633NJL_STATUS1_SAT_SENSOR   0x08  // Sensor saturation flag
#define MMC5633NJL_STATUS1_OTP_READ_DONE 0x10 // OTP read done

// ODR (Output Data Rate) Settings (0x09)
#define MMC5633NJL_ODR_1HZ          0x01
#define MMC5633NJL_ODR_5HZ          0x05
#define MMC5633NJL_ODR_10HZ         0x0A
#define MMC5633NJL_ODR_50HZ         0x32
#define MMC5633NJL_ODR_100HZ        0x64
#define MMC5633NJL_ODR_200HZ        0xC8
#define MMC5633NJL_ODR_255HZ        0xFF

// Resolution and conversion constants
#define MMC5633NJL_RESOLUTION_20BIT 1048576.0f  // 2^20
#define MMC5633NJL_RESOLUTION_18BIT 262144.0f   // 2^18
#define MMC5633NJL_RESOLUTION_16BIT 65536.0f    // 2^16
#define MMC5633NJL_OFFSET           524288.0f   // 2^19 (center point)
#define MMC5633NJL_SENSITIVITY_LSB  16384.0f    // LSB per Gauss (for 18-bit)
#define MMC5633NJL_GAUSS_PER_LSB_20BIT (30.0f / MMC5633NJL_RESOLUTION_20BIT * 2.0f)
#define MMC5633NJL_GAUSS_PER_LSB_18BIT (30.0f / MMC5633NJL_RESOLUTION_18BIT * 2.0f)

// Bandwidth options
typedef enum {
    MMC5633NJL_BW_100HZ = 0,
    MMC5633NJL_BW_200HZ,
    MMC5633NJL_BW_400HZ,
    MMC5633NJL_BW_800HZ
} mmc5633njl_bandwidth_t;

// Output data rate options
typedef enum {
    MMC5633NJL_RATE_1HZ = 1,
    MMC5633NJL_RATE_5HZ = 5,
    MMC5633NJL_RATE_10HZ = 10,
    MMC5633NJL_RATE_50HZ = 50,
    MMC5633NJL_RATE_100HZ = 100,
    MMC5633NJL_RATE_200HZ = 200,
    MMC5633NJL_RATE_255HZ = 255
} mmc5633njl_odr_t;

// Magnetic field data structure (in Gauss)
typedef struct {
    float x;  // X-axis magnetic field in Gauss
    float y;  // Y-axis magnetic field in Gauss
    float z;  // Z-axis magnetic field in Gauss
} mmc5633njl_mag_t;

// Raw data structure (20-bit)
typedef struct {
    uint32_t x;  // X-axis raw data (20-bit)
    uint32_t y;  // Y-axis raw data (20-bit)
    uint32_t z;  // Z-axis raw data (20-bit)
} mmc5633njl_raw_t;

class MMC5633NJL {
public:
    /**
     * @brief Constructor
     * @param address I2C address (default: 0x30)
     */
    MMC5633NJL(uint8_t address = MMC5633NJL_I2C_ADDR);
    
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
     * @brief Read product ID
     * @return Product ID value
     */
    uint8_t getProductID();
    
    /**
     * @brief Software reset
     * @return true if successful, false otherwise
     */
    bool reset();
    
    /**
     * @brief Set bandwidth
     * @param bandwidth Bandwidth setting
     * @return true if successful, false otherwise
     */
    bool setBandwidth(mmc5633njl_bandwidth_t bandwidth);
    
    /**
     * @brief Set output data rate for continuous mode
     * @param odr Output data rate
     * @return true if successful, false otherwise
     */
    bool setOutputDataRate(mmc5633njl_odr_t odr);
    
    /**
     * @brief Enable continuous measurement mode
     * @param enable true to enable, false to disable
     * @return true if successful, false otherwise
     */
    bool setContinuousMode(bool enable);
    
    /**
     * @brief Perform SET operation (degaussing)
     * @return true if successful, false otherwise
     */
    bool performSet();
    
    /**
     * @brief Perform RESET operation (degaussing)
     * @return true if successful, false otherwise
     */
    bool performReset();
    
    /**
     * @brief Enable automatic SET/RESET
     * @param enable true to enable, false to disable
     * @return true if successful, false otherwise
     */
    bool setAutoSetReset(bool enable);
    
    /**
     * @brief Trigger a single measurement
     * @return true if successful, false otherwise
     */
    bool takeMeasurement();
    
    /**
     * @brief Check if measurement is done
     * @return true if done, false otherwise
     */
    bool isMeasurementDone();
    
    /**
     * @brief Read temperature
     * @return Temperature in degrees Celsius
     */
    float readTemperature();
    
    /**
     * @brief Trigger temperature measurement
     * @return true if successful, false otherwise
     */
    bool takeTemperatureMeasurement();
    
    /**
     * @brief Check if temperature measurement is done
     * @return true if done, false otherwise
     */
    bool isTemperatureDone();
    
    /**
     * @brief Read raw magnetic field data (20-bit)
     * @param raw Pointer to raw data structure
     * @return true if successful, false otherwise
     */
    bool readRaw(mmc5633njl_raw_t* raw);
    
    /**
     * @brief Read magnetic field data in Gauss
     * @param mag Pointer to magnetic field data structure
     * @return true if successful, false otherwise
     */
    bool readMagneticField(mmc5633njl_mag_t* mag);
    
    /**
     * @brief Read magnetic field data in Gauss (individual axes)
     * @param x Pointer to X-axis value
     * @param y Pointer to Y-axis value
     * @param z Pointer to Z-axis value
     * @return true if successful, false otherwise
     */
    bool readMagneticField(float* x, float* y, float* z);
    
    /**
     * @brief Read status register
     * @return Status register value
     */
    uint8_t readStatus();

private:
    uint8_t _address;
    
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
};

#endif // MMC5633NJL_H

