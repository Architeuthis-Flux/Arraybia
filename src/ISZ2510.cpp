/**
 * @file ISZ2510.cpp
 * @brief Implementation of ISZ2510 1-axis gyroscope driver
 */

#include "ISZ2510.h"

ISZ2510::ISZ2510(uint8_t address) {
    _address = address;
    _range = ISZ2510_RANGE_250DPS;
    _sensitivity = ISZ2510_SENSITIVITY_250DPS;
    _offset = 0.0f;
}

bool ISZ2510::begin() {
    // Check if device is connected
    if (!isConnected()) {
        return false;
    }
    
    // Reset device
    if (!reset()) {
        return false;
    }
    
    delay(100);  // Wait for reset to complete
    
    // Wake up from sleep mode and set clock source to PLL (best performance)
    // CLKSEL = 1 (PLL), SLEEP = 0, TEMP_DIS = 0
    if (!writeRegister(ISZ2510_REG_PWR_MGMT_1, ISZ2510_PWR_CLKSEL_PLL)) {
        return false;
    }
    
    delay(10);
    
    // Set default range to ±250°/s
    if (!setRange(ISZ2510_RANGE_250DPS)) {
        return false;
    }
    
    // Set default DLPF to 92Hz
    if (!setDLPF(ISZ2510_DLPF_92HZ_BW)) {
        return false;
    }
    
    // Set sample rate divider to 9 (100Hz with 1kHz internal sample rate)
    if (!setSampleRateDivider(9)) {
        return false;
    }
    
    delay(10);
    
    // Perform calibration
    calibrate(100);
    
    return true;
}

bool ISZ2510::isConnected() {
    Wire.beginTransmission(_address);
    return (Wire.endTransmission() == 0);
}

uint8_t ISZ2510::getDeviceID() {
    uint8_t id = 0;
    readRegister(ISZ2510_REG_WHO_AM_I, &id);
    return id;
}

bool ISZ2510::setRange(isz2510_range_t range) {
    uint8_t gyroConfig = 0;
    
    // Read current GYRO_CONFIG register
    if (!readRegister(ISZ2510_REG_GYRO_CONFIG, &gyroConfig)) {
        return false;
    }
    
    // Clear FS_SEL bits and set new range
    gyroConfig &= ~ISZ2510_FS_SEL_MASK;
    
    switch (range) {
        case ISZ2510_RANGE_250DPS:
            gyroConfig |= ISZ2510_FS_SEL_250;
            _sensitivity = ISZ2510_SENSITIVITY_250DPS;
            break;
        case ISZ2510_RANGE_500DPS:
            gyroConfig |= ISZ2510_FS_SEL_500;
            _sensitivity = ISZ2510_SENSITIVITY_500DPS;
            break;
        case ISZ2510_RANGE_1000DPS:
            gyroConfig |= ISZ2510_FS_SEL_1000;
            _sensitivity = ISZ2510_SENSITIVITY_1000DPS;
            break;
        case ISZ2510_RANGE_2000DPS:
            gyroConfig |= ISZ2510_FS_SEL_2000;
            _sensitivity = ISZ2510_SENSITIVITY_2000DPS;
            break;
        default:
            return false;
    }
    
    _range = range;
    
    return writeRegister(ISZ2510_REG_GYRO_CONFIG, gyroConfig);
}

isz2510_range_t ISZ2510::getRange() {
    return _range;
}

bool ISZ2510::setDLPF(isz2510_dlpf_t dlpf) {
    uint8_t configReg = 0;
    
    // Read current CONFIG register
    if (!readRegister(ISZ2510_REG_CONFIG, &configReg)) {
        return false;
    }
    
    // Clear DLPF_CFG bits and set new filter
    configReg &= ~ISZ2510_DLPF_CFG_MASK;
    
    switch (dlpf) {
        case ISZ2510_DLPF_250HZ_BW:
            configReg |= ISZ2510_DLPF_250HZ;
            break;
        case ISZ2510_DLPF_184HZ_BW:
            configReg |= ISZ2510_DLPF_184HZ;
            break;
        case ISZ2510_DLPF_92HZ_BW:
            configReg |= ISZ2510_DLPF_92HZ;
            break;
        case ISZ2510_DLPF_41HZ_BW:
            configReg |= ISZ2510_DLPF_41HZ;
            break;
        case ISZ2510_DLPF_20HZ_BW:
            configReg |= ISZ2510_DLPF_20HZ;
            break;
        case ISZ2510_DLPF_10HZ_BW:
            configReg |= ISZ2510_DLPF_10HZ;
            break;
        case ISZ2510_DLPF_5HZ_BW:
            configReg |= ISZ2510_DLPF_5HZ;
            break;
        case ISZ2510_DLPF_3600HZ_BW:
            configReg |= ISZ2510_DLPF_3600HZ;
            break;
        default:
            return false;
    }
    
    return writeRegister(ISZ2510_REG_CONFIG, configReg);
}

bool ISZ2510::setSampleRateDivider(uint8_t divider) {
    return writeRegister(ISZ2510_REG_SMPLRT_DIV, divider);
}

bool ISZ2510::readRaw(isz2510_raw_t* raw) {
    if (!raw) {
        return false;
    }
    
    uint8_t buffer[2];
    
    // Read Z-axis gyro data
    if (!readRegisters(ISZ2510_REG_GYRO_ZOUT_H, buffer, 2)) {
        return false;
    }
    
    // Combine bytes into 16-bit signed value
    raw->z = (int16_t)((buffer[0] << 8) | buffer[1]);
    
    return true;
}

bool ISZ2510::readGyro(isz2510_gyro_t* gyro) {
    if (!gyro) {
        return false;
    }
    
    isz2510_raw_t raw;
    
    if (!readRaw(&raw)) {
        return false;
    }
    
    // Convert raw value to °/s using current sensitivity and apply calibration offset
    gyro->z = ((float)raw.z / _sensitivity) - _offset;
    
    return true;
}

bool ISZ2510::readGyro(float* z) {
    if (!z) {
        return false;
    }
    
    isz2510_gyro_t gyro;
    
    if (!readGyro(&gyro)) {
        return false;
    }
    
    *z = -gyro.z;
    
    return true;
}

float ISZ2510::readTemperature() {
    uint8_t buffer[2];
    
    if (!readRegisters(ISZ2510_REG_TEMP_OUT_H, buffer, 2)) {
        return 0.0f;
    }
    
    int16_t tempRaw = (int16_t)((buffer[0] << 8) | buffer[1]);
    
    // Convert to temperature in Celsius
    // Temperature = 35 + ((tempRaw + 13200) / 280)
    return 35.0f + ((float)tempRaw + ISZ2510_TEMP_OFFSET) / ISZ2510_TEMP_SENSITIVITY;
}

bool ISZ2510::reset() {
    // Set DEVICE_RESET bit in PWR_MGMT_1 to trigger reset
    if (!writeRegister(ISZ2510_REG_PWR_MGMT_1, ISZ2510_PWR_DEVICE_RESET)) {
        return false;
    }
    
    delay(100);  // Wait for reset to complete (datasheet says 20ms for power-on)
    
    return true;
}

bool ISZ2510::setSleep(bool sleep) {
    uint8_t pwrMgmt1 = 0;
    
    // Read current power management 1 register
    if (!readRegister(ISZ2510_REG_PWR_MGMT_1, &pwrMgmt1)) {
        return false;
    }
    
    if (sleep) {
        pwrMgmt1 |= ISZ2510_PWR_SLEEP;
    } else {
        pwrMgmt1 &= ~ISZ2510_PWR_SLEEP;
    }
    
    return writeRegister(ISZ2510_REG_PWR_MGMT_1, pwrMgmt1);
}

bool ISZ2510::calibrate(uint16_t samples) {
    float sum = 0.0f;
    uint16_t validSamples = 0;
    
    // Collect samples and calculate average
    for (uint16_t i = 0; i < samples; i++) {
        isz2510_raw_t raw;
        
        if (readRaw(&raw)) {
            sum += (float)raw.z / _sensitivity;
            validSamples++;
        }
        
        delay(10);  // Small delay between samples
    }
    
    if (validSamples > 0) {
        _offset = sum / (float)validSamples;
        return true;
    }
    
    return false;
}

float ISZ2510::getOffset() {
    return _offset;
}

void ISZ2510::setOffset(float offset) {
    _offset = offset;
}

bool ISZ2510::writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(_address);
    Wire.write(reg);
    Wire.write(value);
    return (Wire.endTransmission() == 0);
}

bool ISZ2510::readRegister(uint8_t reg, uint8_t* value) {
    if (!value) {
        return false;
    }
    
    Wire.beginTransmission(_address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    
    if (Wire.requestFrom(_address, (uint8_t)1) != 1) {
        return false;
    }
    
    *value = Wire.read();
    return true;
}

bool ISZ2510::readRegisters(uint8_t reg, uint8_t* buffer, uint8_t length) {
    if (!buffer || length == 0) {
        return false;
    }
    
    Wire.beginTransmission(_address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    
    if (Wire.requestFrom(_address, length) != length) {
        return false;
    }
    
    for (uint8_t i = 0; i < length; i++) {
        buffer[i] = Wire.read();
    }
    
    return true;
}

void ISZ2510::updateSensitivity() {
    switch (_range) {
        case ISZ2510_RANGE_250DPS:
            _sensitivity = ISZ2510_SENSITIVITY_250DPS;
            break;
        case ISZ2510_RANGE_500DPS:
            _sensitivity = ISZ2510_SENSITIVITY_500DPS;
            break;
        case ISZ2510_RANGE_1000DPS:
            _sensitivity = ISZ2510_SENSITIVITY_1000DPS;
            break;
        case ISZ2510_RANGE_2000DPS:
            _sensitivity = ISZ2510_SENSITIVITY_2000DPS;
            break;
    }
}

