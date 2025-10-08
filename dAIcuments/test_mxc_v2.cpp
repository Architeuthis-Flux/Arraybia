/**
 * @file test_mxc_v2.cpp
 * @brief Test program for MXC4005XC_v2 driver
 * 
 * To use this: Temporarily rename arraybia.cpp and compile this instead
 */

#include <Arduino.h>
#include <Wire.h>
#include "MXC4005XC_v2.h"

#define I2C_SDA_PIN PIN_PC2
#define I2C_SCL_PIN PIN_PC3

MXC4005XC_v2 accel(0x15);

void setup() {
    // Initialize Serial
    Serial4.begin(115200);
    delay(500);
    
    Serial4.println("\n\n\n");
    Serial4.println("==========================================");
    Serial4.println("  MXC4005XC_v2 Driver Test");
    Serial4.println("  Strictly Following Datasheet");
    Serial4.println("==========================================\n");
    
    // Initialize I2C at 400kHz
    Wire.pins(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.begin();
    Wire.setClock(400000);
    
    Serial4.println("[I2C] Initialized at 400kHz");
    Serial4.println();
    
    // Test 1: Check I2C connection
    Serial4.print("[TEST 1] I2C Connection... ");
    if (accel.isConnected()) {
        Serial4.println("OK");
    } else {
        Serial4.println("FAILED - No ACK from sensor");
        while(1);
    }
    
    // Test 2: Read Device ID
    Serial4.print("[TEST 2] Device ID (0x0E)... ");
    uint8_t device_id = accel.readDeviceID();
    Serial4.print("0x");
    Serial4.print(device_id, HEX);
    if (device_id == 0x02) {
        Serial4.println(" - OK");
    } else {
        Serial4.println(" - UNEXPECTED (should be 0x02)");
    }
    
    // Test 3: Read Who Am I
    Serial4.print("[TEST 3] Who Am I (0x0F)... 0x");
    Serial4.println(accel.readWhoAmI(), HEX);
    
    // Test 4: Check OTP status BEFORE initialization
    Serial4.print("[TEST 4] OTP Status (before init)... ");
    uint8_t status_before = accel.readStatus();
    Serial4.print("STATUS=0x");
    Serial4.print(status_before, HEX);
    Serial4.print(" ORD=");
    Serial4.println((status_before & 0x10) ? "1 (loaded)" : "0 (not loaded)");
    
    // Test 5: Initialize sensor
    Serial4.println("\n[TEST 5] Initializing sensor...");
    Serial4.println("  - Waiting for OTP calibration to load...");
    Serial4.println("  - Configuring registers...");
    Serial4.println("  - Verifying writes...");
    
    if (accel.begin()) {
        Serial4.println("  INITIALIZATION: SUCCESS\n");
    } else {
        Serial4.println("  INITIALIZATION: FAILED\n");
        Serial4.println("Possible reasons:");
        Serial4.println("  - OTP failed to load (timeout after 500ms)");
        Serial4.println("  - Register writes not accepted");
        Serial4.println("  - Sensor not responding properly");
        while(1);
    }
    
    // Test 6: Read registers after initialization
    Serial4.println("[TEST 6] Register values after init:");
    uint8_t status_after = accel.readStatus();
    uint8_t ctrl = accel.readControl();
    uint8_t det = accel.readDetection();
    
    Serial4.print("  STATUS (0x02)    = 0x");
    Serial4.print(status_after, HEX);
    Serial4.print(" - ORD=");
    Serial4.print((status_after & 0x10) ? "1" : "0");
    Serial4.print(", ORIZ=");
    Serial4.print((status_after >> 2) & 0x03, BIN);
    Serial4.print(", ORIXY=");
    Serial4.println(status_after & 0x03, BIN);
    
    Serial4.print("  CONTROL (0x0D)   = 0x");
    Serial4.print(ctrl, HEX);
    Serial4.print(" - PD=");
    Serial4.print(ctrl & 0x01);
    Serial4.print(", FSR=");
    Serial4.print((ctrl >> 5) & 0x03);
    Serial4.print(", Cksel=");
    Serial4.println((ctrl >> 4) & 0x01);
    
    Serial4.print("  DETECTION (0x0C) = 0x");
    Serial4.print(det, HEX);
    if (det == 0x00) {
        Serial4.println(" - WARNING: Still reads 0x00! Writes may not be working.");
    } else {
        Serial4.println();
    }
    
    // Test 7: Temperature reading
    Serial4.print("\n[TEST 7] Temperature... ");
    float temp = accel.readTemperature();
    Serial4.print(temp, 1);
    Serial4.print(" °C");
    if (temp < -40 || temp > 85) {
        Serial4.println(" - OUT OF RANGE! Sensor may not be working.");
    } else if (temp < 10 || temp > 40) {
        Serial4.println(" - Unusual but possible");
    } else {
        Serial4.println(" - Normal room temperature range");
    }
    
    // Test 8: Read raw registers directly
    Serial4.println("\n[TEST 8] Raw acceleration registers:");
    Wire.beginTransmission(0x15);
    Wire.write(0x03);
    Wire.endTransmission(false);
    Wire.requestFrom((uint8_t)0x15, (uint8_t)6);
    
    Serial4.print("  Bytes: ");
    for (int i = 0; i < 6; i++) {
        uint8_t b = Wire.read();
        Serial4.print("0x");
        if (b < 0x10) Serial4.print("0");
        Serial4.print(b, HEX);
        Serial4.print(" ");
    }
    Serial4.println();
    
    // Test 9: Read acceleration (raw)
    Serial4.println("\n[TEST 9] Reading acceleration (raw 12-bit):");
    mxc4005xc_raw_data_t raw;
    if (accel.readRaw(&raw)) {
        Serial4.print("  X = ");
        Serial4.print(raw.x);
        Serial4.print(" (0x");
        Serial4.print(raw.x & 0xFFF, HEX);
        Serial4.println(")");
        
        Serial4.print("  Y = ");
        Serial4.print(raw.y);
        Serial4.print(" (0x");
        Serial4.print(raw.y & 0xFFF, HEX);
        Serial4.println(")");
        
        Serial4.print("  Z = ");
        Serial4.print(raw.z);
        Serial4.print(" (0x");
        Serial4.print(raw.z & 0xFFF, HEX);
        Serial4.println(")");
        
        if (raw.x == -2048 && raw.y == -2048 && raw.z == -2048) {
            Serial4.println("  WARNING: All axes = -2048 (0x800) - sensor not measuring!");
        }
    } else {
        Serial4.println("  READ FAILED!");
    }
    
    // Test 10: Read acceleration (g)
    Serial4.println("\n[TEST 10] Reading acceleration (g):");
    mxc4005xc_accel_data_t accel_data;
    if (accel.readAcceleration(&accel_data)) {
        Serial4.print("  X = ");
        Serial4.print(accel_data.x, 3);
        Serial4.println(" g");
        
        Serial4.print("  Y = ");
        Serial4.print(accel_data.y, 3);
        Serial4.println(" g");
        
        Serial4.print("  Z = ");
        Serial4.print(accel_data.z, 3);
        Serial4.println(" g");
        
        if (accel_data.x < -1.95 && accel_data.y < -1.95 && accel_data.z < -1.95) {
            Serial4.println("  PROBLEM: All axes stuck at -2.0g");
        } else {
            Serial4.println("  SUCCESS: Sensor is producing varying data!");
        }
    } else {
        Serial4.println("  READ FAILED!");
    }
    
    Serial4.println("\n==========================================");
    Serial4.println("  Initialization Complete");
    Serial4.println("  Starting continuous reading...");
    Serial4.println("==========================================\n");
    
    delay(1000);
}

void loop() {
    mxc4005xc_accel_data_t data;
    
    if (accel.readAcceleration(&data)) {
        Serial4.print("X: ");
        Serial4.print(data.x, 3);
        Serial4.print(" g  |  Y: ");
        Serial4.print(data.y, 3);
        Serial4.print(" g  |  Z: ");
        Serial4.print(data.z, 3);
        Serial4.println(" g");
    } else {
        Serial4.println("Read failed!");
    }
    
    delay(100);
}

