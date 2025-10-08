/**
 * @file MXC4005XC_v2.cpp
 * @brief Minimal MXC4005XC driver implementation
 * 
 * STRICTLY follows MEMSIC MXC400xXC Datasheet Rev.B (2015/04/24)
 * Every operation is documented with datasheet page reference
 */

#include "MXC4005XC_v2.h"

// ============================================================================
// CONSTRUCTOR
// ============================================================================

MXC4005XC_v2::MXC4005XC_v2(uint8_t i2c_address) {
    _i2c_address = i2c_address;
    _range = MXC4005XC_RANGE_2G;
    _sensitivity = MXC4005XC_SENSITIVITY_2G;
}

// ============================================================================
// INITIALIZATION - Datasheet doesn't specify a detailed power-up sequence
// We will follow minimal safe approach
// ============================================================================

bool MXC4005XC_v2::begin() {
    // Step 1: Wait for power-up
    // Datasheet Table 1: "Operating Voltage Rise Time: 8ms"
    delay(10);
    
    // Step 2: Check I2C communication
    if (!isConnected()) {
        return false;
    }
    
    delay(5);
    
    // Step 3: Verify Device ID (Datasheet Page 12: "0x0E: Device ID, currently has a value of 0x02")
    uint8_t device_id = readDeviceID();
    if (device_id != MXC4005XC_DEVICE_ID_VALUE) {
        return false;
    }
    
    // Step 4: CRITICAL - Wait for OTP calibration to load
    // Datasheet Page 10: "ORD indicates that the OTP memory has been read"
    // Without OTP loaded, sensor outputs invalid data
    uint8_t status = 0;
    uint8_t attempts = 0;
    const uint8_t MAX_ATTEMPTS = 500;  // 5000ms max wait
    
    while (attempts < MAX_ATTEMPTS) {
        status = readStatus();
        if (status & MXC4005XC_STATUS_ORD) {
            break;  // OTP loaded successfully
        }
        delay(10);
        attempts++;
    }
    
    if (!(status & MXC4005XC_STATUS_ORD)) {
        // OTP never loaded - sensor won't produce valid data
        return false;
    }
    
    // Step 4.5: CRITICAL - Software reset to clear any stuck state!
    // Datasheet Page 9: Writing 1 to SW_RST bit (bit 3) in INT_CLR1 (0x01) resets the part
    // "The reset remains active as long as the current I2C transfer is active"
    writeRegister(MXC4005XC_REG_INT_CLR1, 0x08);  // Bit 3 = SW_RST
    delay(100);  // Wait for reset to complete and sensor to stabilize
    
    // After reset, wait for OTP to reload
    attempts = 0;
    while (attempts < MAX_ATTEMPTS) {
        status = readStatus();
        if (status & MXC4005XC_STATUS_ORD) {
            break;  // OTP loaded successfully after reset
        }
        delay(10);
        attempts++;
    }
    
    if (!(status & MXC4005XC_STATUS_ORD)) {
        // OTP failed to reload after reset
        return false;
    }
    
    // Step 5: Read current CONTROL register state
    // Don't assume reset values - READ FIRST
    uint8_t ctrl = readControl();
    
    // Step 6: Ensure sensor is NOT in power-down mode
    // Datasheet Page 12: "Setting PD = 1 places MXC400xXC into a low-power, non-functional power down state"
    // We want PD=0 (normal mode), FSR=00 (±2g), Cksel=0
    // CRITICAL: Bit D4 (Cksel) MUST be 0 - "The part may be damaged if this bit is set to a 1"
    
    ctrl &= ~MXC4005XC_CTRL_PD;      // Clear PD bit (normal mode)
    ctrl &= ~MXC4005XC_CTRL_CKSEL;   // MUST be 0 (don't use external clock)
    ctrl &= ~MXC4005XC_CTRL_FSR_MASK; // Clear FSR bits
    ctrl |= MXC4005XC_CTRL_FSR_2G;   // Set ±2g range
    
    if (!writeRegister(MXC4005XC_REG_CONTROL, ctrl)) {
        return false;
    }
    
    // Step 7: Verify write succeeded by reading back
    delay(10);
    uint8_t ctrl_readback = readControl();
    if ((ctrl_readback & 0x71) != (ctrl & 0x71)) {  // Check PD, FSR, Cksel bits only
        // Write failed or register not responding
        return false;
    }
    
    // Step 8: Wait for sensor to stabilize in normal mode
    // Datasheet doesn't specify, but thermal sensors need settling time
    delay(100);
    
    // Step 9: Configure DETECTION register with safe defaults
    // Datasheet Page 12, Table 21: shake/orientation detection
    // Use: SHM=0, SHTH=001 (0.5g), SHC=00 (8 readings), ORC=00 (16 readings)
    uint8_t detection = 0x10;
    if (!writeRegister(MXC4005XC_REG_DETECTION, detection)) {
        // Note: This may fail if DETECTION is not writable in some modes
        // Don't fail initialization if this doesn't work
    }
    
    delay(20);
    
    // Step 10: CRITICAL - Enable interrupts to start measurements!
    // Even though we don't use the INT pin, enabling interrupts might be
    // required to activate the measurement engine.
    // Datasheet Page 11: INT_MASK registers enable interrupts
    
    // Enable data ready interrupt (DRDYE bit in INT_MASK1)
    // This may be required to start continuous measurements
    writeRegister(MXC4005XC_REG_INT_MASK1, 0x01);  // DRDYE = 1
    
    delay(10);
    
    // Step 11: Clear any pending interrupts
    // Write 0xFF to clear all interrupt sources
    writeRegister(MXC4005XC_REG_INT_CLR0, 0xFF);
    writeRegister(MXC4005XC_REG_INT_CLR1, 0xFF);
    
    // Step 12: Wait for first measurement to be ready
    // Datasheet Page 2: ODR = 100Hz, so 10ms per sample
    delay(50);  // Wait for 5 samples
    
    return true;
}

// ============================================================================
// I2C COMMUNICATION
// ============================================================================

bool MXC4005XC_v2::isConnected() {
    Wire.beginTransmission(_i2c_address);
    return (Wire.endTransmission() == 0);
}

bool MXC4005XC_v2::writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(_i2c_address);
    Wire.write(reg);
    Wire.write(value);
    return (Wire.endTransmission() == 0);
}

bool MXC4005XC_v2::readRegister(uint8_t reg, uint8_t* value) {
    if (!value) {
        return false;
    }
    
    // Datasheet Page 7, Figure 9: I2C protocol requires repeated START
    Wire.beginTransmission(_i2c_address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {  // false = repeated START
        return false;
    }
    
    if (Wire.requestFrom(_i2c_address, (uint8_t)1) != 1) {
        return false;
    }
    
    *value = Wire.read();
    return true;
}

bool MXC4005XC_v2::readRegisters(uint8_t reg, uint8_t* buffer, uint8_t length) {
    if (!buffer || length == 0) {
        return false;
    }
    
    Wire.beginTransmission(_i2c_address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {  // Repeated START
        return false;
    }
    
    if (Wire.requestFrom(_i2c_address, length) != length) {
        return false;
    }
    
    for (uint8_t i = 0; i < length; i++) {
        buffer[i] = Wire.read();
    }
    
    return true;
}

// ============================================================================
// REGISTER ACCESSORS
// ============================================================================

uint8_t MXC4005XC_v2::readDeviceID() {
    uint8_t id = 0;
    readRegister(MXC4005XC_REG_DEVICE_ID, &id);
    return id;
}

uint8_t MXC4005XC_v2::readWhoAmI() {
    uint8_t who = 0;
    readRegister(MXC4005XC_REG_WHO_AM_I, &who);
    return who;
}

uint8_t MXC4005XC_v2::readStatus() {
    uint8_t status = 0;
    readRegister(MXC4005XC_REG_STATUS, &status);
    return status;
}

uint8_t MXC4005XC_v2::readControl() {
    uint8_t ctrl = 0;
    readRegister(MXC4005XC_REG_CONTROL, &ctrl);
    return ctrl;
}

uint8_t MXC4005XC_v2::readDetection() {
    uint8_t det = 0;
    readRegister(MXC4005XC_REG_DETECTION, &det);
    return det;
}

bool MXC4005XC_v2::isOTPLoaded() {
    uint8_t status = readStatus();
    return (status & MXC4005XC_STATUS_ORD) != 0;
}

// ============================================================================
// ACCELERATION DATA READING
// Datasheet Pages 10-11, Tables 12-17
// ============================================================================

bool MXC4005XC_v2::readRaw(mxc4005xc_raw_data_t* data) {
    if (!data) {
        return false;
    }
    
    // Read all 6 bytes: XOUT_UPPER, XOUT_LOWER, YOUT_UPPER, YOUT_LOWER, ZOUT_UPPER, ZOUT_LOWER
    // Datasheet Page 10: Registers 0x03-0x08
    uint8_t buffer[6];
    if (!readRegisters(MXC4005XC_REG_XOUT_UPPER, buffer, 6)) {
        return false;
    }
    
    // Datasheet Pages 10-11, Tables 12-17:
    // XOUT_UPPER [7:0] = XOUT[11:4]
    // XOUT_LOWER [7:4] = XOUT[3:0], bits [3:0] = 0
    // Format: 12-bit 2's complement, range -2048 to +2047
    
    // Combine upper and lower bytes
    uint16_t x_raw = ((uint16_t)buffer[0] << 8) | buffer[1];
    uint16_t y_raw = ((uint16_t)buffer[2] << 8) | buffer[3];
    uint16_t z_raw = ((uint16_t)buffer[4] << 8) | buffer[5];
    
    // Shift right by 4 to align 12-bit value
    // Then sign-extend from 12-bit to 16-bit
    data->x = (int16_t)(x_raw >> 4);
    data->y = (int16_t)(y_raw >> 4);
    data->z = (int16_t)(z_raw >> 4);
    
    // Sign extension for 12-bit values
    if (data->x & 0x0800) data->x |= 0xF000;  // Negative
    if (data->y & 0x0800) data->y |= 0xF000;
    if (data->z & 0x0800) data->z |= 0xF000;
    
    return true;
}

bool MXC4005XC_v2::readAcceleration(mxc4005xc_accel_data_t* data) {
    if (!data) {
        return false;
    }
    
    mxc4005xc_raw_data_t raw;
    if (!readRaw(&raw)) {
        return false;
    }
    
    // Convert raw to g using sensitivity
    // Datasheet Page 2, Table 1: Sensitivity depends on FSR
    data->x = (float)raw.x / _sensitivity;
    data->y = (float)raw.y / _sensitivity;
    data->z = (float)raw.z / _sensitivity;
    
    return true;
}

// ============================================================================
// TEMPERATURE READING
// Datasheet Page 11, Table 18
// ============================================================================

float MXC4005XC_v2::readTemperature() {
    uint8_t temp_raw = 0;
    
    if (!readRegister(MXC4005XC_REG_TOUT, &temp_raw)) {
        return -999.0f;  // Error value
    }
    
    // Datasheet Page 11:
    // "Output is in 2's complement format. The nominal value of TOUT[7:0] is 0 
    //  at a temperature of 25°C, and the sensitivity of the output is 
    //  approximately 0.586°C/LSB"
    
    int8_t temp_signed = (int8_t)temp_raw;  // Convert to signed
    
    return MXC4005XC_TEMP_OFFSET + ((float)temp_signed * MXC4005XC_TEMP_SENSITIVITY);
}

// ============================================================================
// CONFIGURATION
// ============================================================================

bool MXC4005XC_v2::setRange(mxc4005xc_range_t range) {
    // Read current control register
    uint8_t ctrl = readControl();
    
    // Clear FSR bits
    ctrl &= ~MXC4005XC_CTRL_FSR_MASK;
    
    // Set new range
    switch (range) {
        case MXC4005XC_RANGE_2G:
            ctrl |= MXC4005XC_CTRL_FSR_2G;
            _range = MXC4005XC_RANGE_2G;
            _sensitivity = MXC4005XC_SENSITIVITY_2G;
            break;
        case MXC4005XC_RANGE_4G:
            ctrl |= MXC4005XC_CTRL_FSR_4G;
            _range = MXC4005XC_RANGE_4G;
            _sensitivity = MXC4005XC_SENSITIVITY_4G;
            break;
        case MXC4005XC_RANGE_8G:
            ctrl |= MXC4005XC_CTRL_FSR_8G;
            _range = MXC4005XC_RANGE_8G;
            _sensitivity = MXC4005XC_SENSITIVITY_8G;
            break;
        default:
            return false;
    }
    
    // Datasheet Page 12: "FSRE (FSR enable) bit in register address 0x19 must be set 
    // to 1 by factory programming. If FSRE is 0, the FSR[1:0] bits are ignored"
    // We can't access register 0x19, so we just write and hope it works
    
    if (!writeRegister(MXC4005XC_REG_CONTROL, ctrl)) {
        return false;
    }
    
    delay(10);
    
    // Verify
    uint8_t ctrl_readback = readControl();
    if ((ctrl_readback & MXC4005XC_CTRL_FSR_MASK) != (ctrl & MXC4005XC_CTRL_FSR_MASK)) {
        // FSR may not be changeable if FSRE bit isn't set at factory
        return false;
    }
    
    return true;
}

mxc4005xc_range_t MXC4005XC_v2::getRange() {
    return _range;
}

bool MXC4005XC_v2::setPowerMode(bool power_down) {
    uint8_t ctrl = readControl();
    
    if (power_down) {
        ctrl |= MXC4005XC_CTRL_PD;   // Set PD=1 for power-down
    } else {
        ctrl &= ~MXC4005XC_CTRL_PD;  // Clear PD=0 for normal mode
    }
    
    // CRITICAL: Don't touch Cksel bit (must stay 0)
    ctrl &= ~MXC4005XC_CTRL_CKSEL;
    
    if (!writeRegister(MXC4005XC_REG_CONTROL, ctrl)) {
        return false;
    }
    
    if (!power_down) {
        // Wait for sensor to stabilize after waking up
        delay(100);
    }
    
    return true;
}

void MXC4005XC_v2::updateSensitivity() {
    switch (_range) {
        case MXC4005XC_RANGE_2G:
            _sensitivity = MXC4005XC_SENSITIVITY_2G;
            break;
        case MXC4005XC_RANGE_4G:
            _sensitivity = MXC4005XC_SENSITIVITY_4G;
            break;
        case MXC4005XC_RANGE_8G:
            _sensitivity = MXC4005XC_SENSITIVITY_8G;
            break;
    }
}

