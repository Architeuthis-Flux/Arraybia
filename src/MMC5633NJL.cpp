/**
 * @file MMC5633NJL.cpp
 * @brief Implementation of MMC5633NJL 3-axis magnetometer driver
 */

#include "MMC5633NJL.h"

MMC5633NJL::MMC5633NJL(uint8_t address) {
    _address = address;
}

bool MMC5633NJL::begin() {
    // Check if device is connected
    if (!isConnected()) {
        return false;
    }
    
    // Verify product ID
    uint8_t productID = getProductID();
    if (productID != MMC5633NJL_PRODUCT_ID) {
        return false;
    }
    
    // Software reset
    if (!reset()) {
        return false;
    }
    
    delay(10);
    
    // Set default bandwidth to 100Hz
    if (!setBandwidth(MMC5633NJL_BW_200HZ)) {
        return false;
    }
    
    // Enable automatic SET/RESET for better accuracy
    if (!setAutoSetReset(true)) {
        return false;
    }
    
    // Perform initial SET/RESET to degauss the sensor
    // performSet();
    // delay(5);
    // performReset();
    // delay(10);
    
    
    return true;
}

bool MMC5633NJL::isConnected() {
    Wire.beginTransmission(_address);
    return (Wire.endTransmission() == 0);
}

uint8_t MMC5633NJL::getProductID() {
    uint8_t id = 0;
    readRegister(MMC5633NJL_REG_PRODUCTID, &id);
    return id;
}

bool MMC5633NJL::reset() {
    uint8_t ctrl1 = MMC5633NJL_CTRL1_SW_RST;
    return writeRegister(MMC5633NJL_REG_CTRL1, ctrl1);
}

bool MMC5633NJL::setBandwidth(mmc5633njl_bandwidth_t bandwidth) {
    uint8_t ctrl1 = 0;
    
    // Read current control register
    if (!readRegister(MMC5633NJL_REG_CTRL1, &ctrl1)) {
        return false;
    }
    
    // Clear bandwidth bits and set new bandwidth
    ctrl1 &= ~MMC5633NJL_CTRL1_BW_MASK;
    
    switch (bandwidth) {
        case MMC5633NJL_BW_100HZ:
            ctrl1 |= MMC5633NJL_CTRL1_BW_100HZ;
            break;
        case MMC5633NJL_BW_200HZ:
            ctrl1 |= MMC5633NJL_CTRL1_BW_200HZ;
            break;
        case MMC5633NJL_BW_400HZ:
            ctrl1 |= MMC5633NJL_CTRL1_BW_400HZ;
            break;
        case MMC5633NJL_BW_800HZ:
            ctrl1 |= MMC5633NJL_CTRL1_BW_800HZ;
            break;
        default:
            return false;
    }
    
    return writeRegister(MMC5633NJL_REG_CTRL1, ctrl1);
}

bool MMC5633NJL::setOutputDataRate(mmc5633njl_odr_t odr) {
    uint8_t odrValue = (uint8_t)odr;
    return writeRegister(MMC5633NJL_REG_ODR, odrValue);
}

bool MMC5633NJL::setContinuousMode(bool enable) {
    uint8_t ctrl2 = 0;
    
    // Read current control register
    if (!readRegister(MMC5633NJL_REG_CTRL2, &ctrl2)) {
        return false;
    }
    
    if (enable) {
        ctrl2 |= MMC5633NJL_CTRL2_CMM_EN;
    } else {
        ctrl2 &= ~MMC5633NJL_CTRL2_CMM_EN;
    }
    
    return writeRegister(MMC5633NJL_REG_CTRL2, ctrl2);
}

bool MMC5633NJL::performSet() {
    return writeRegister(MMC5633NJL_REG_CTRL0, MMC5633NJL_CTRL0_SET);
}

bool MMC5633NJL::performReset() {
    return writeRegister(MMC5633NJL_REG_CTRL0, MMC5633NJL_CTRL0_RESET);
}

bool MMC5633NJL::setAutoSetReset(bool enable) {
    uint8_t ctrl0 = 0;
    
    // Read current control register
    if (!readRegister(MMC5633NJL_REG_CTRL0, &ctrl0)) {
        return false;
    }
    
    if (enable) {
        ctrl0 |= MMC5633NJL_CTRL0_AUTO_SR_EN;
    } else {
        ctrl0 &= ~MMC5633NJL_CTRL0_AUTO_SR_EN;
    }
    
    return writeRegister(MMC5633NJL_REG_CTRL0, ctrl0);
}

bool MMC5633NJL::takeMeasurement() {
    return writeRegister(MMC5633NJL_REG_CTRL0, MMC5633NJL_CTRL0_TM_M);
}

bool MMC5633NJL::isMeasurementDone() {
    uint8_t status = readStatus();
    return (status & MMC5633NJL_STATUS1_MEAS_M_DONE) != 0;
}

float MMC5633NJL::readTemperature() {
    uint8_t tempRaw = 0;
    
    readRegister(MMC5633NJL_REG_TOUT, &tempRaw);
    
    // Convert to temperature in Celsius
    // Temperature = (tempRaw * 0.7) - 75
    return ((float)tempRaw * 0.7f) - 75.0f;
}

bool MMC5633NJL::takeTemperatureMeasurement() {
    return writeRegister(MMC5633NJL_REG_CTRL0, MMC5633NJL_CTRL0_TM_T);
}

bool MMC5633NJL::isTemperatureDone() {
    uint8_t status = readStatus();
    return (status & MMC5633NJL_STATUS1_MEAS_T_DONE) != 0;
}

bool MMC5633NJL::readRaw(mmc5633njl_raw_t* raw) {
    if (!raw) {
        return false;
    }
    
    uint8_t buffer[9];
    
    // Read all 9 bytes of magnetic field data (0x00 to 0x08)
    if (!readRegisters(MMC5633NJL_REG_XOUT0, buffer, 9)) {
        return false;
    }
    
    // Combine bytes into 20-bit values per datasheet
    // Data format:
    // buffer[0]: XOUT0 - X[19:12]
    // buffer[1]: XOUT1 - X[11:4]
    // buffer[2]: YOUT0 - Y[19:12]
    // buffer[3]: YOUT1 - Y[11:4]
    // buffer[4]: ZOUT0 - Z[19:12]
    // buffer[5]: ZOUT1 - Z[11:4]
    // buffer[6]: XOUT2 - X[3:0] in bits [7:4], bits [3:0] are 0
    // buffer[7]: YOUT2 - Y[3:0] in bits [7:4], bits [3:0] are 0
    // buffer[8]: ZOUT2 - Z[3:0] in bits [7:4], bits [3:0] are 0
    
    // Reconstruct 20-bit values (bits [3:0] are in upper nibble of each register)
    raw->x = ((uint32_t)buffer[0] << 12) | ((uint32_t)buffer[1] << 4) | ((buffer[6] >> 4) & 0x0F);
    raw->y = ((uint32_t)buffer[2] << 12) | ((uint32_t)buffer[3] << 4) | ((buffer[7] >> 4) & 0x0F);
    raw->z = ((uint32_t)buffer[4] << 12) | ((uint32_t)buffer[5] << 4) | ((buffer[8] >> 4) & 0x0F);
    
    return true;
}

bool MMC5633NJL::readMagneticField(mmc5633njl_mag_t* mag) {
    if (!mag) {
        return false;
    }
    
    mmc5633njl_raw_t raw;
    
    if (!readRaw(&raw)) {
        return false;
    }
    
    // Convert raw 20-bit values to Gauss
    // The output is centered at 2^19 (524288)
    // Full scale is ±30 Gauss over 20-bit range
    // Gauss = (raw - 524288) * (30.0 / 524288)
    
    mag->x = ((float)raw.x - 524288.0f) * (30.0f / 524288.0f);
    mag->y = ((float)raw.y - 524288.0f) * (30.0f / 524288.0f);
    mag->z = ((float)raw.z - 524288.0f) * (30.0f / 524288.0f);
    
    return true;
}

bool MMC5633NJL::readMagneticField(float* x, float* y, float* z) {
    if (!x || !y || !z) {
        return false;
    }
    
    mmc5633njl_mag_t mag;
    
    if (!readMagneticField(&mag)) {
        return false;
    }
    
    *x = mag.x;
    *y = mag.y;
    *z = mag.z;
    
    return true;
}

uint8_t MMC5633NJL::readStatus() {
    uint8_t status = 0;
    readRegister(MMC5633NJL_REG_STATUS1, &status);
    return status;
}

bool MMC5633NJL::writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(_address);
    Wire.write(reg);
    Wire.write(value);
    return (Wire.endTransmission() == 0);
}

bool MMC5633NJL::readRegister(uint8_t reg, uint8_t* value) {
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

bool MMC5633NJL::readRegisters(uint8_t reg, uint8_t* buffer, uint8_t length) {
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

