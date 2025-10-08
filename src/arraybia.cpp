/**
 * @file arraybia.cpp
 * @brief Main application for LED matrix display with sensor integration
 * 
 * This application integrates:
 * - MXC4005XC 3-axis accelerometer
 * - MMC5633NJL 3-axis magnetometer
 * - ISZ2510 1-axis gyroscope
 * 
 * All sensor data is output on Serial4 in nicely formatted readings
 */

#include <Arduino.h>
#include <Wire.h>
#include "LEDMatrix.h"
#include "bitmaps.h"
#include "MXC4005XC_v2.h"
#include "MMC5633NJL.h"
#include "ISZ2510.h"
#include "MultiDirectionalButton.h"

// ========== Pin Definitions ==========
// I2C Pins
#define I2C_SDA_PIN PIN_PC2
#define I2C_SCL_PIN PIN_PC3

// Row Pins (16 rows)
#define ROW_1  PIN_PD0
#define ROW_2  PIN_PD1
#define ROW_3  PIN_PD2
#define ROW_4  PIN_PD3
#define ROW_5  PIN_PD4
#define ROW_6  PIN_PD5
#define ROW_7  PIN_PD6
#define ROW_8  PIN_PD7
#define ROW_9  PIN_PF0
#define ROW_10 PIN_PF1
#define ROW_11 PIN_PF2
#define ROW_12 PIN_PF3
#define ROW_13 PIN_PF4
#define ROW_14 PIN_PF5
#define ROW_15 PIN_PB4
#define ROW_16 PIN_PB5

// Column Pins (16 columns)
#define COL_1  PIN_PA0
#define COL_2  PIN_PA1
#define COL_3  PIN_PA2
#define COL_4  PIN_PA3
#define COL_5  PIN_PA4
#define COL_6  PIN_PA5
#define COL_7  PIN_PA6
#define COL_8  PIN_PA7
#define COL_9  PIN_PB0
#define COL_10 PIN_PB1
#define COL_11 PIN_PB2
#define COL_12 PIN_PB3
#define COL_13 PIN_PC4
#define COL_14 PIN_PC5
#define COL_15 PIN_PC6
#define COL_16 PIN_PC7

// Multi-directional button
#define BUTTON_PIN PIN_PE2

// ========== Global Objects ==========
// Sensor objects
MXC4005XC_v2 accelerometer(0x15);  // MXC4005XC at address 0x15
MMC5633NJL magnetometer(0x30);  // MMC5633NJL at address 0x30
ISZ2510 gyroscope(0x68);        // ISZ2510 at address 0x68

// LED matrix object
LEDMatrix ledMatrix;

// Multi-directional button object
MultiDirectionalButton button(BUTTON_PIN, 50);  // 50ms debounce

// ========== Global Variables ==========
bool accelInitialized = false;
bool magInitialized = false;
bool gyroInitialized = false;

// Timing variables
unsigned long lastSensorRead = 0;
const unsigned long SENSOR_READ_INTERVAL = 8;  // Read sensors every 100ms
unsigned long serialLineCounter = 0;

// Magnetometer smoothing (running average)
float mag_smooth_x = 0.0f;
float mag_smooth_y = 0.0f;
float mag_smooth_z = 0.0f;
bool mag_smooth_initialized = false;

// Debug mode
bool debugMode = false;  // Toggle between particle sim and magnetometer debug view

// ========== Particle System ==========
#define NUM_PARTICLES 13
struct Particle {
    float x, y;        // Position (0-15 range for 16x16 matrix)
    float vx, vy;      // Velocity
    float mass;        // Particle mass (affects inertia)
    bool active;       // Whether particle is active
};

Particle particles[NUM_PARTICLES];

// Display buffer for particle simulation
uint16_t particleBuffer[16];

// ========== Axis Mapping Configuration ==========
// Allows remapping sensor physical axes to display logical axes
// Useful when sensor is mounted in different orientation than expected

enum AxisID {
    AXIS_NONE = 0,   // Not used
    AXIS_X = 1,      // Map to X axis
    AXIS_Y = 2,      // Map to Y axis
    AXIS_Z = 3       // Map to Z axis
};

struct AxisMapping {
    AxisID source;   // Which sensor axis to use (X, Y, or Z)
    int8_t sign;     // +1 or -1 to invert direction
};

// ========== Tunable Sensitivity Settings ==========
struct SensorSettings {
    // Accelerometer sensitivity (per axis)
    float accel_x_scale;
    float accel_y_scale;
    float accel_z_scale;
    
    // Magnetometer sensitivity (per axis)
    float mag_x_scale;
    float mag_y_scale;
    float mag_z_scale;
    
    // Gyroscope sensitivity
    float gyro_z_scale;
    
    // Axis mapping for accelerometer (sensor → display)
    // Maps sensor physical axes to display logical axes
    AxisMapping accel_map_x;    // Which sensor axis drives display X
    AxisMapping accel_map_y;    // Which sensor axis drives display Y
    AxisMapping accel_map_z;    // Which sensor axis drives display Z (depth effect)
    
    // Axis mapping for magnetometer (sensor → display)
    AxisMapping mag_map_x;      // Which sensor axis drives magnetic X
    AxisMapping mag_map_y;      // Which sensor axis drives magnetic Y
    AxisMapping mag_map_z;      // Which sensor axis drives magnetic Z
    
    // Rotation offset for magnetometer (in degrees)
    // Applied AFTER axis mapping to handle angled mounting (e.g., 45°)
    float mag_rotation_angle;
    
    // Magnetometer smoothing
    float mag_smoothing;        // Exponential moving average alpha (0-1)
                                // Higher = more responsive, Lower = more smoothed
                                // 0.1 = smooth (90% old, 10% new)
                                // 0.5 = balanced
                                // 1.0 = no smoothing (instant response)
    
    // Physics parameters
    float damping;              // Air resistance (0-1, higher = more damping)
    float mag_damping;          // Magnetic force damping (0-1, separate from air resistance)
    float bounce;               // Wall bounce coefficient (0-1)
    float repulsion_strength;   // Inter-particle repulsion
    float repulsion_distance;   // Distance at which repulsion starts
    float collision_radius;     // Radius for hard collisions
};

// Default settings - tuned for good visual effect
SensorSettings settings = {
    // Accelerometer scales (gravity effect)
    .accel_x_scale = 20.0f,
    .accel_y_scale = 20.0f,
    .accel_z_scale = 10.8f,  // Z has less visual effect on 2D display
    
    // Magnetometer scales (attraction effect)
    .mag_x_scale = 0.0f,
    .mag_y_scale = 0.0f,
    .mag_z_scale = 0.00f,    // Z has less visual effect
    
    // Gyroscope scale (rotation effect)
    .gyro_z_scale = -0.009f,
    
    // Accelerometer axis mapping (default: identity mapping)
    // Display X = Sensor X (positive)
    // Display Y = Sensor Y (positive)
    // Display Z = Sensor Z (positive)
    .accel_map_x = {AXIS_Y, -1},
    .accel_map_y = {AXIS_X, +1},
    .accel_map_z = {AXIS_Z, +1},
    
    // Magnetometer axis mapping (default: identity mapping)
    .mag_map_x = {AXIS_X, +1},
    .mag_map_y = {AXIS_Y, +1},
    .mag_map_z = {AXIS_Z, +1},
    
    // Magnetometer rotation offset (45° for angled mounting)
    .mag_rotation_angle = 0.0f,
    
    // Magnetometer smoothing (exponential moving average)
    .mag_smoothing = 0.1f,          // Smooth: 10% new, 90% old (reduces jitter)
    
    // Physics
    .damping = 0.9975f,              // Air resistance for general motion
    .mag_damping = 0.999f,           // Separate damping for magnetic forces (lower = stronger pull)
    .bounce = 0.35f,
    .repulsion_strength = 0.6f,   // Increased from 0 to prevent clustering
    .repulsion_distance = 2.0f,    // Start repelling within 2 pixels
    .collision_radius = 0.55f       // Particle "size" for collision
};

// ========== Function Prototypes ==========
void initializeSensors();
void initializeParticles();
void readAndPrintSensors();
void updateParticles(float ax, float ay, float az, float mx, float my, float mz, float gz);
void applyInterParticleForces();
void resolveParticleCollisions();
void renderParticles();
void updatePhysicsAndRender();
void displayParticleSimulation();
void printFormattedSensorData(float ax, float ay, float az, 
                              float mx, float my, float mz, 
                              float gz);
void printSerialHeader();
void processSerialCommands();
void printSettings();
void processButtonInput();
void flashParameterFeedback(int row, int duration);
float applyAxisMapping(float sensorX, float sensorY, float sensorZ, const AxisMapping& mapping);
void remapSensorAxes(float sensorX, float sensorY, float sensorZ,
                     const AxisMapping& mapX, const AxisMapping& mapY, const AxisMapping& mapZ,
                     float* outX, float* outY, float* outZ);
void rotate2D(float x, float y, float angleDegrees, float* outX, float* outY);
void renderMagnetometerDebug(float mx, float my, float mz);

// ========== Setup Function ==========
void setup() {
    // Configure PORT directions for LED matrix FIRST (before any I2C or Serial)
    PORTA.DIR = 0b11111111;
    PORTB.DIR = 0b11111111;
    PORTC.DIR = 0b11111111;
    PORTD.DIR = 0b11111111;
    PORTE.DIR = 0b00000000;  // All inputs
    PORTF.DIR = 0b01111111;
    
    // CRITICAL: Enable pull-up on PE3 (MXC4005XC INT pin)
    // INT pin is open-drain active-low and REQUIRES a pull-up to VIO
    // PE3 is bit 3 of PORTE
    PORTE.OUT = 0b00001000;  // Enable pull-up on PE3 (INT pin)
    
    // Initialize Serial4 for sensor data output
    Serial4.begin(115200);
    delay(500);  // Give serial more time to stabilize
    
    // Send some newlines to clear any garbage
    Serial4.println();
    Serial4.println();
    Serial4.println();
    Serial4.flush();
    delay(100);
    
    Serial4.println("===========================================");
    Serial4.println("  ArrayBia Sensor System Initialization");
    Serial4.println("===========================================");
    Serial4.println();
    Serial4.flush();
    
    // Initialize I2C
    Wire.pins(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.begin();
    Wire.setClock(400000);  // Set I2C to 400kHz (FAST mode)
    
    Serial4.println("[I2C] Initialized at 400kHz");
    Serial4.println("[I2C] SDA: PIN_PC2, SCL: PIN_PC3");
    Serial4.println();
    Serial4.flush();
    delay(100);
    
    // Initialize LED matrix
    ledMatrix.begin();
    Serial4.println("[LED] Matrix initialized");
    Serial4.println("[LED] Timer interrupt enabled for asynchronous refresh");
    Serial4.println("[LED] Refresh rate: 1kHz per row = 62.5Hz full display");
    Serial4.println();
    Serial4.flush();
    
    // Initialize multi-directional button
    button.begin();
    Serial4.println("[BTN] Multi-directional button initialized");
    Serial4.println("[BTN] Pin: PE2 (ADC input)");
    Serial4.println("[BTN] Controls:");
    Serial4.println("      UP: Increase gravity sensitivity");
    Serial4.println("      DOWN: Decrease gravity sensitivity");
    Serial4.println("      RIGHT: Increase damping (more viscous)");
    Serial4.println("      LEFT: Decrease damping (more fluid)");
    Serial4.println("      PRESS: Cycle through physics presets");
    Serial4.println();
    Serial4.flush();
    
    // Initialize sensors
    initializeSensors();
    
    // Initialize particle system
    initializeParticles();
    
    // Trigger first magnetometer measurement for particle display
    if (magInitialized) {
        magnetometer.takeMeasurement();
    }
    
    Serial4.println();
    Serial4.println("===========================================");
    Serial4.println("  Initialization Complete");
    Serial4.println("===========================================");
    Serial4.println();
    Serial4.println("Starting magnetic particle simulation...");
    Serial4.println();
    
    // Print initial header for sensor data
    printSerialHeader();
    Serial4.flush();
    
    delay(500);
}

// ========== Main Loop ==========
void loop() {
    unsigned long currentMillis = millis();
    
    // NOTE: Display refresh now handled automatically by TCB0 timer interrupt!
    // No need to call displayParticleSimulation() manually anymore.
    // The timer ISR calls ledMatrix.refreshRow() at 1kHz, giving us smooth multiplexing
    // even when I2C operations block the main loop.
    
    // Process button input for parameter adjustment
    processButtonInput();
    
    // Process any serial commands for tuning
    processSerialCommands();
    
    // Update physics and render at controlled rate (50Hz)
    updatePhysicsAndRender();
    
    // Read and print sensor data at specified interval (10Hz)
    if (currentMillis - lastSensorRead >= SENSOR_READ_INTERVAL) {
        lastSensorRead = currentMillis;
        readAndPrintSensors();
    }
}

// ========== Sensor Initialization ==========
void initializeSensors() {
    Serial4.println("Initializing sensors...");
    Serial4.println();
    
    // Initialize MXC4005XC Accelerometer
    Serial4.print("[ACCEL] MXC4005XC (0x15)... ");
    delay(50);  // Give sensor time to power up
    
    if (accelerometer.begin()) {
        accelInitialized = true;
        Serial4.println("OK");
        
        // === DIAGNOSTIC TEST SUITE ===
        Serial4.println("\n        === Running Diagnostic Tests ===");
        
        // Test 1: Device ID
        Serial4.print("        [1] Device ID (0x0E): 0x");
        uint8_t devID = accelerometer.readDeviceID();
        Serial4.print(devID, HEX);
        if (devID == 0x02) {
            Serial4.println(" ✓");
        } else {
            Serial4.println(" ✗ UNEXPECTED!");
        }
        
        // Test 2: Who Am I
        Serial4.print("        [2] Who Am I (0x0F): 0x");
        Serial4.println(accelerometer.readWhoAmI(), HEX);
        
        // Test 3: OTP Status
        Serial4.print("        [3] OTP Calibration: ");
        uint8_t status = accelerometer.readStatus();
        Serial4.print("STATUS=0x");
        Serial4.print(status, HEX);
        if (status & 0x10) {
            Serial4.println(" ✓ LOADED");
        } else {
            Serial4.println(" ✗ NOT LOADED!");
        }
        
        // Test 4: Control Register (should be 0x00 after init)
        Serial4.print("        [4] Control Reg Write Test: ");
        uint8_t ctrl = accelerometer.readControl();
        Serial4.print("0x");
        Serial4.print(ctrl, HEX);
        if ((ctrl & 0x01) == 0) {  // PD=0 (not powered down)
            Serial4.println(" ✓ Normal mode");
        } else {
            Serial4.println(" ✗ Power down mode!");
        }
        
        // Test 5: Detection Register Write Test
        Serial4.print("        [5] Detection Reg Write Test: ");
        uint8_t det_before = accelerometer.readDetection();
        Serial4.print("Read=0x");
        Serial4.print(det_before, HEX);
        
        // Try to write a test pattern
        Wire.beginTransmission(0x15);
        Wire.write(0x0C);  // DETECTION register
        Wire.write(0x10);  // Test pattern
        uint8_t writeResult = Wire.endTransmission();
        delay(10);
        uint8_t det_after = accelerometer.readDetection();
        
        Serial4.print(" → Write 0x10 → Read=0x");
        Serial4.print(det_after, HEX);
        if (det_after == 0x10) {
            Serial4.println(" ✓ WRITE OK");
        } else if (det_after == det_before) {
            Serial4.println(" ✗ WRITE IGNORED!");
        } else {
            Serial4.println(" ? UNEXPECTED");
        }
        
        // Test 6: Temperature (I2C read test)
        Serial4.print("        [6] Temperature Read: ");
        // Read raw TOUT register
        uint8_t tempRaw = 0;
        Wire.beginTransmission(0x15);
        Wire.write(0x09);  // TOUT register
        Wire.endTransmission(false);
        Wire.requestFrom((uint8_t)0x15, (uint8_t)1);
        if (Wire.available()) tempRaw = Wire.read();
        
        Serial4.print("Raw=0x");
        Serial4.print(tempRaw, HEX);
        Serial4.print(" → ");
        
        float temp = accelerometer.readTemperature();
        Serial4.print(temp, 1);
        Serial4.print(" °C ");
        if (temp > 10 && temp < 40) {
            Serial4.println("✓ Reasonable");
        } else {
            Serial4.println("✗ Out of range!");
        }
        
        // Test 7: Raw Acceleration Registers
        Serial4.print("        [7] Raw Accel Registers: ");
        uint8_t rawData[6];
        Wire.beginTransmission(0x15);
        Wire.write(0x03);  // XOUT_UPPER
        Wire.endTransmission(false);
        Wire.requestFrom((uint8_t)0x15, (uint8_t)6);
        for(int i = 0; i < 6; i++) {
            rawData[i] = Wire.available() ? Wire.read() : 0;
        }
        
        bool allStuck = true;
        for(int i = 0; i < 6; i += 2) {
            if (rawData[i] != 0x80 || rawData[i+1] != 0x00) {
                allStuck = false;
                break;
            }
        }
        
        for(int i = 0; i < 6; i++) {
            Serial4.print("0x");
            if (rawData[i] < 0x10) Serial4.print("0");
            Serial4.print(rawData[i], HEX);
            Serial4.print(" ");
        }
        
        if (allStuck) {
            Serial4.println("✗ STUCK!");
        } else {
            Serial4.println("✓ Varying");
        }
        
        // Test 8: Acceleration Reading
        Serial4.print("        [8] Acceleration Test: ");
        mxc4005xc_raw_data_t raw;
        if (accelerometer.readRaw(&raw)) {
            Serial4.print("Raw X=");
            Serial4.print(raw.x);
            Serial4.print(" Y=");
            Serial4.print(raw.y);
            Serial4.print(" Z=");
            Serial4.print(raw.z);
            
            if (raw.x == -2048 && raw.y == -2048 && raw.z == -2048) {
                Serial4.println(" ✗ STUCK at -2048!");
            } else {
                Serial4.println(" ✓ Reading");
            }
        } else {
            Serial4.println("✗ READ FAILED!");
        }
        
        // Test 9: Converted Acceleration
        Serial4.print("        [9] Acceleration (g): ");
        mxc4005xc_accel_data_t test_accel;
        if (accelerometer.readAcceleration(&test_accel)) {
            Serial4.print("X=");
            Serial4.print(test_accel.x, 3);
            Serial4.print(" Y=");
            Serial4.print(test_accel.y, 3);
            Serial4.print(" Z=");
            Serial4.print(test_accel.z, 3);
            
            if ((test_accel.x < -1.95f && test_accel.x > -2.05f) && 
                (test_accel.y < -1.95f && test_accel.y > -2.05f) && 
                (test_accel.z < -1.95f && test_accel.z > -2.05f)) {
                Serial4.println(" ✗ ALL -2.0g!");
            } else {
                Serial4.println(" ✓ OK");
            }
        } else {
            Serial4.println("✗ READ FAILED!");
        }
        
        Serial4.println("        === Diagnostic Tests Complete ===\n");
        Serial4.print("        Range: ±2g");
        Serial4.println();
    } else {
        accelInitialized = false;
        Serial4.println("FAILED");
        Serial4.println("        Could not communicate with accelerometer");
        Serial4.println("        Check I2C wiring and address");
    }
    
    Serial4.println();
    
    // Initialize MMC5633NJL Magnetometer
    Serial4.print("[MAG]   MMC5633NJL (0x30)... ");
    if (magnetometer.begin()) {
        magInitialized = true;
        Serial4.println("OK");
        Serial4.print("        Product ID: 0x");
        Serial4.println(magnetometer.getProductID(), HEX);
        Serial4.print("        Range: ±30 Gauss");
        Serial4.println();
    } else {
        magInitialized = false;
        Serial4.println("FAILED");
    }
    
    Serial4.println();
    
    // Initialize ISZ2510 Gyroscope
    Serial4.print("[GYRO]  ISZ2510 (0x68)... ");
    if (gyroscope.begin()) {
        gyroInitialized = true;
        Serial4.println("OK");
        Serial4.print("        Device ID: 0x");
        Serial4.println(gyroscope.getDeviceID(), HEX);
        Serial4.print("        Range: ±250°/s");
        Serial4.println();
        Serial4.print("        Calibration offset: ");
        Serial4.print(gyroscope.getOffset(), 3);
        Serial4.println(" °/s");
    } else {
        gyroInitialized = false;
        Serial4.println("FAILED");
    }
    
    Serial4.println();
    Serial4.flush();
    // Summary
    int totalSensors = 3;
    int initSensors = (accelInitialized ? 1 : 0) + 
                      (magInitialized ? 1 : 0) + 
                      (gyroInitialized ? 1 : 0);
    
    Serial4.print("Sensors initialized: ");
    Serial4.print(initSensors);
    Serial4.print("/");
    Serial4.println(totalSensors);
    Serial4.flush();
}

// ========== Read and Print Sensors ==========
void readAndPrintSensors() {
    float ax = -999.0f, ay = -999.0f, az = -999.0f;  // Use obvious error values
    float mx = -999.0f, my = -999.0f, mz = -999.0f;
    float gz = -999.0f;
    
    bool accelRead = false;
    bool magRead = false;
    bool gyroRead = false;
    
    // Read accelerometer
    if (accelInitialized) {
        mxc4005xc_accel_data_t accel_data;
        accelRead = accelerometer.readAcceleration(&accel_data);
        if (!accelRead) {
            Serial4.println("[ERROR] Failed to read accelerometer - I2C communication issue");
            // Set to zero instead of error value for cleaner output
            ax = ay = az = 0.0f;
        } else {
            ax = accel_data.x;
            ay = accel_data.y;
            az = accel_data.z;
            
            // Check for suspicious values that indicate sensor isn't responding
            if (ax < -2.5f || ay < -2.5f || az < -2.5f) {
                Serial4.println("[WARNING] Accelerometer returning invalid data - possible sensor issue");
                ax = ay = az = 0.0f;
                accelRead = false;
            }
        }
    }
    
    // Read magnetometer
    if (magInitialized) {
        // Trigger measurement
        magnetometer.takeMeasurement();
        delay(10);  // Wait for measurement to complete
        
        // Check if measurement is done
        if (magnetometer.isMeasurementDone()) {
            magRead = magnetometer.readMagneticField(&mx, &my, &mz);
            if (!magRead) {
                Serial4.println("[ERROR] Failed to read magnetometer");
                mx = my = mz = 0.0f;
            }
        } else {
            mx = my = mz = 0.0f;
        }
    }
    
    // Read gyroscope
    if (gyroInitialized) {
        gyroRead = gyroscope.readGyro(&gz);
        if (!gyroRead) {
            Serial4.println("[ERROR] Failed to read gyroscope");
            gz = 0.0f;
        }
    }
    
    // Print formatted sensor data (print even if some failed, with zeros)
    printFormattedSensorData(ax, ay, az, mx, my, mz, gz);
}

// ========== Print Serial Header ==========
void printSerialHeader() {
    Serial4.println();
    Serial4.println("  Time  |    Accel (g)     |    Mag (Gauss)    |  Gyro");
    Serial4.println("  (ms)  |   X     Y     Z  |    X     Y     Z  | (°/s)");
    Serial4.println("--------+------------------+-------------------+-------");
}

// ========== Print Formatted Sensor Data ==========
void printFormattedSensorData(float ax, float ay, float az, 
                              float mx, float my, float mz, 
                              float gz) {
    // Print header every 25 lines for easy reading
    if (serialLineCounter % 25 == 0 && serialLineCounter > 0) {
        printSerialHeader();
    }
    serialLineCounter++;
    
    // Time column (6 chars)
    unsigned long t = millis() / 1000;  // Convert to seconds
    
    // Print time with padding
    if (t < 100000) Serial4.print(" ");
    if (t < 10000) Serial4.print(" ");
    if (t < 1000) Serial4.print(" ");
    if (t < 100) Serial4.print(" ");
    if (t < 10) Serial4.print(" ");
    Serial4.print(t);
    Serial4.print(" | ");
    
    // Print accelerometer data (5 chars each: -X.XX)
    if (ax >= 0) Serial4.print(" ");
    if (ax > -10 && ax < 10) Serial4.print(" ");
    Serial4.print(ax, 2);
    Serial4.print(" ");
    
    if (ay >= 0) Serial4.print(" ");
    if (ay > -10 && ay < 10) Serial4.print(" ");
    Serial4.print(ay, 2);
    Serial4.print(" ");
    
    if (az >= 0) Serial4.print(" ");
    if (az > -10 && az < 10) Serial4.print(" ");
    Serial4.print(az, 2);
    Serial4.print(" | ");
    
    // Print magnetometer data (5 chars each)
    if (mx >= 0) Serial4.print(" ");
    if (mx > -10 && mx < 10) Serial4.print(" ");
    Serial4.print(mx, 2);
    Serial4.print(" ");
    
    if (my >= 0) Serial4.print(" ");
    if (my > -10 && my < 10) Serial4.print(" ");
    Serial4.print(my, 2);
    Serial4.print(" ");
    
    if (mz >= 0) Serial4.print(" ");
    if (mz > -10 && mz < 10) Serial4.print(" ");
    Serial4.print(mz, 2);
    Serial4.print(" | ");
    
    // Print gyroscope data (6 chars: -XXX.X)
    if (gz >= 0) Serial4.print(" ");
    if (gz > -100 && gz < 100) Serial4.print(" ");
    if (gz > -10 && gz < 10) Serial4.print(" ");
    Serial4.print(gz, 1);
    
    Serial4.println();
    
    // Flush less frequently to improve performance
    if (serialLineCounter % 5 == 0) {
        Serial4.flush();
    }
}

// ========== Initialize Particle System ==========
void initializeParticles() {
    // Distribute particles randomly across the display
    for (int i = 0; i < NUM_PARTICLES; i++) {
        particles[i].x = random(0, 1600) / 100.0;  // 0-15.99
        particles[i].y = random(0, 1600) / 100.0;  // 0-15.99
        particles[i].vx = 0.0;
        particles[i].vy = 0.0;
        particles[i].mass = 1.0;
        particles[i].active = true;
    }
    
    Serial4.println("[PARTICLES] Initialized ");
    Serial4.print("            Count: ");
    Serial4.println(NUM_PARTICLES);
}

// ========== Apply Single Axis Mapping ==========
// Maps one sensor axis value using the mapping configuration
float applyAxisMapping(float sensorX, float sensorY, float sensorZ, const AxisMapping& mapping) {
    float value = 0.0f;
    
    switch (mapping.source) {
        case AXIS_X:
            value = sensorX;
            break;
        case AXIS_Y:
            value = sensorY;
            break;
        case AXIS_Z:
            value = sensorZ;
            break;
        case AXIS_NONE:
        default:
            value = 0.0f;
            break;
    }
    
    // Apply sign inversion if needed
    return value * mapping.sign;
}

// ========== Remap All Sensor Axes ==========
// Transforms sensor coordinate system to display coordinate system
void remapSensorAxes(float sensorX, float sensorY, float sensorZ,
                     const AxisMapping& mapX, const AxisMapping& mapY, const AxisMapping& mapZ,
                     float* outX, float* outY, float* outZ) {
    *outX = applyAxisMapping(sensorX, sensorY, sensorZ, mapX);
    *outY = applyAxisMapping(sensorX, sensorY, sensorZ, mapY);
    *outZ = applyAxisMapping(sensorX, sensorY, sensorZ, mapZ);
}

// ========== 2D Rotation ==========
// Rotates a 2D point around the origin by angleDegrees
// Useful for handling sensors mounted at an angle
void rotate2D(float x, float y, float angleDegrees, float* outX, float* outY) {
    // Convert degrees to radians
    float angleRad = angleDegrees * DEG_TO_RAD;
    
    // Standard 2D rotation matrix:
    // [cos(θ)  -sin(θ)] [x]
    // [sin(θ)   cos(θ)] [y]
    float cosTheta = cos(angleRad);
    float sinTheta = sin(angleRad);
    
    *outX = x * cosTheta - y * sinTheta;
    *outY = x * sinTheta + y * cosTheta;
}

// ========== Update Particle Physics ==========
void updateParticles(float ax, float ay, float az, float mx, float my, float mz, float gz) {
    const float DT = 0.1;  // Time step
    
    // === STEP 1: Remap sensor axes to display axes ===
    float accel_display_x, accel_display_y, accel_display_z;
    float mag_display_x, mag_display_y, mag_display_z;
    
    // Apply accelerometer axis mapping
    remapSensorAxes(ax, ay, az,
                    settings.accel_map_x, settings.accel_map_y, settings.accel_map_z,
                    &accel_display_x, &accel_display_y, &accel_display_z);
    
    // Apply magnetometer axis mapping
    remapSensorAxes(mx, my, mz,
                    settings.mag_map_x, settings.mag_map_y, settings.mag_map_z,
                    &mag_display_x, &mag_display_y, &mag_display_z);
    
    // Apply magnetometer rotation offset (for angled mounting)
    if (settings.mag_rotation_angle != 0.0f) {
        float rotated_mx, rotated_my;
        rotate2D(mag_display_x, mag_display_y, settings.mag_rotation_angle, 
                 &rotated_mx, &rotated_my);
        mag_display_x = rotated_mx;
        mag_display_y = rotated_my;
    }
    
    // === STEP 2: Apply exponential moving average to magnetometer ===
    // This smooths out sensor noise and provides stable magnetic field direction
    if (!mag_smooth_initialized) {
        // Initialize with first reading
        mag_smooth_x = mag_display_x;
        mag_smooth_y = mag_display_y;
        mag_smooth_z = mag_display_z;
        mag_smooth_initialized = true;
    } else {
        // Exponential moving average: new_avg = alpha * new + (1-alpha) * old
        float alpha = settings.mag_smoothing;
        mag_smooth_x = alpha * mag_display_x + (1.0f - alpha) * mag_smooth_x;
        mag_smooth_y = alpha * mag_display_y + (1.0f - alpha) * mag_smooth_y;
        mag_smooth_z = alpha * mag_display_z + (1.0f - alpha) * mag_smooth_z;
    }
    
    // Use smoothed values for physics
    mx = mag_smooth_x;
    my = mag_smooth_y;
    mz = mag_smooth_z;
    
    // From this point forward, use the remapped and smoothed values
    ax = accel_display_x;
    ay = accel_display_y;
    az = accel_display_z;
    
    // === STEP 3: Calculate magnetic field as directional force ===
    // Instead of calculating an attraction "point", treat magnetic field as a vector
    // This creates a uniform force field (like wind or current) rather than point attraction
    float magStrength = sqrt(mx*mx + my*my + mz*mz);
    
    // Normalize magnetic vector to get direction
    float magDirX = 0.0f;
    float magDirY = 0.0f;
    if (magStrength > 0.01f) {  // Avoid division by zero
        magDirX = mx / magStrength;
        magDirY = my / magStrength;
    }
    
    // Scale magnetic strength using per-axis scaling
    float magScaledX = mx * settings.mag_x_scale;
    float magScaledY = my * settings.mag_y_scale;
    
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // === FORCE 1: Gravity from Accelerometer (per-axis scaling) ===
        float gravityX = ax * settings.accel_x_scale;
        float gravityY = ay * settings.accel_y_scale;
        // Z-axis can affect both X and Y for 3D tilt effect
        float gravityZ = az * settings.accel_z_scale;
        
        // === FORCE 2: Magnetic Force (Directional/Uniform Field) ===
        // Apply magnetic force as a uniform vector field (like wind or current)
        // All particles experience the same force direction and magnitude
        float magForceX = magScaledX;
        float magForceY = magScaledY;
        
        // Apply magnetic damping to magnetic forces (separate from air resistance)
        magForceX *= settings.mag_damping;
        magForceY *= settings.mag_damping;
        
        // === FORCE 3: Rotational Force from Gyroscope ===
        // Rotate particles around the center of the display
        float rxFromCenter = particles[i].x - 7.5f;
        float ryFromCenter = particles[i].y - 7.5f;
        
        float gyroForceX = -ryFromCenter * gz * settings.gyro_z_scale;
        float gyroForceY = rxFromCenter * gz * settings.gyro_z_scale;
        
        // === Apply All Forces ===
        particles[i].vx += (gravityX + magForceX + gyroForceX + gravityZ * 0.1) * DT;
        particles[i].vy += (gravityY + magForceY + gyroForceY + gravityZ * 0.1) * DT;
        
        // Apply general air resistance damping
        particles[i].vx *= settings.damping;
        particles[i].vy *= settings.damping;
        
        // Update position
        particles[i].x += particles[i].vx * DT;
        particles[i].y += particles[i].vy * DT;
        
        // === Boundary Collision with Bounce ===
        if (particles[i].x < 0) {
            particles[i].x = 0;
            particles[i].vx = abs(particles[i].vx) * settings.bounce;
        } else if (particles[i].x > 15) {
            particles[i].x = 15;
            particles[i].vx = -abs(particles[i].vx) * settings.bounce;
        }
        
        if (particles[i].y < 0) {
            particles[i].y = 0;
            particles[i].vy = abs(particles[i].vy) * settings.bounce;
        } else if (particles[i].y > 15) {
            particles[i].y = 15;
            particles[i].vy = -abs(particles[i].vy) * settings.bounce;
        }
    }
}

// ========== Apply Inter-Particle Forces ==========
// This prevents particles from clustering at the same point
void applyInterParticleForces() {
    // O(n²) collision detection - fine for 25 particles
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        for (int j = i + 1; j < NUM_PARTICLES; j++) {
            if (!particles[j].active) continue;
            
            // Calculate distance between particles
            float dx = particles[j].x - particles[i].x;
            float dy = particles[j].y - particles[i].y;
            float dist = sqrt(dx*dx + dy*dy);
            
            // Skip if too far apart
            if (dist > settings.repulsion_distance) continue;
            if (dist < 0.01) dist = 0.01;  // Prevent division by zero
            
            // Calculate repulsion force (inverse square law)
            // Force increases rapidly as particles get closer
            float repulsion = settings.repulsion_strength / (dist * dist);
            repulsion = constrain(repulsion, 0, 5.0);  // Cap maximum force
            
            // Apply force in opposite directions
            float fx = (dx / dist) * repulsion;
            float fy = (dy / dist) * repulsion;
            
            // Apply to both particles (Newton's third law)
            particles[i].vx -= fx;
            particles[i].vy -= fy;
            particles[j].vx += fx;
            particles[j].vy += fy;
        }
    }
}

// ========== Resolve Particle Collisions ==========
// Elastic collision physics when particles actually touch
void resolveParticleCollisions() {
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        for (int j = i + 1; j < NUM_PARTICLES; j++) {
            if (!particles[j].active) continue;
            
            float dx = particles[j].x - particles[i].x;
            float dy = particles[j].y - particles[i].y;
            float dist = sqrt(dx*dx + dy*dy);
            
            // Check if particles are colliding (within 2x collision radius)
            float minDist = settings.collision_radius * 2.0;
            if (dist < minDist && dist > 0.01) {
                // Normalize collision vector
                float nx = dx / dist;
                float ny = dy / dist;
                
                // Relative velocity
                float dvx = particles[j].vx - particles[i].vx;
                float dvy = particles[j].vy - particles[i].vy;
                
                // Relative velocity in collision normal direction
                float dvn = dvx * nx + dvy * ny;
                
                // Don't resolve if particles are moving apart
                if (dvn > 0) continue;
                
                // Elastic collision (assuming equal mass)
                // Coefficient of restitution (bounciness)
                float restitution = 0.8;
                float impulse = -(1.0 + restitution) * dvn / 2.0;
                
                // Apply impulse
                particles[i].vx -= impulse * nx;
                particles[i].vy -= impulse * ny;
                particles[j].vx += impulse * nx;
                particles[j].vy += impulse * ny;
                
                // Separate particles to prevent overlap
                float overlap = minDist - dist;
                float separationX = nx * overlap * 0.5;
                float separationY = ny * overlap * 0.5;
                
                particles[i].x -= separationX;
                particles[i].y -= separationY;
                particles[j].x += separationX;
                particles[j].y += separationY;
            }
        }
    }
}

// ========== Render Particles to Buffer ==========
void renderParticles() {
    // Clear buffer
    for (int i = 0; i < 16; i++) {
        particleBuffer[i] = 0;
    }
    
    // Draw each particle
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // Convert float position to integer pixel
        int px = (int)(particles[i].x + 0.5);
        int py = (int)(particles[i].y + 0.5);
        
        // Bounds check
        if (px >= 0 && px < 16 && py >= 0 && py < 16) {
            // Set pixel in buffer (MSB is leftmost pixel)
            particleBuffer[py] |= (1 << (15 - px));
        }
    }
}

// ========== Update Physics and Render ==========
void updatePhysicsAndRender() {
    // Get latest sensor readings
    static float last_ax = 0, last_ay = 0, last_az = 0;
    static float last_mx = 0, last_my = 0, last_mz = 0;
    static float last_gz = 0;
    static unsigned long lastMagTrigger = 0;
    static unsigned long lastPhysicsUpdate = 0;
    
    unsigned long currentTime = millis();
    
    // Update physics at controlled rate (every 20ms = 50Hz)
    if (currentTime - lastPhysicsUpdate >= 20) {
        lastPhysicsUpdate = currentTime;
        
        // Read accelerometer (fast, non-blocking)
        if (accelInitialized) {
            mxc4005xc_accel_data_t accel_data;
            if (accelerometer.readAcceleration(&accel_data)) {
                last_ax = accel_data.x;
                last_ay = accel_data.y;
                last_az = accel_data.z;
            }
        }
        
        // Read magnetometer (needs triggered measurement)
        if (magInitialized) {
            // Check if measurement is ready from previous trigger
            if (magnetometer.isMeasurementDone()) {
                magnetometer.readMagneticField(&last_mx, &last_my, &last_mz);
                // Trigger next measurement immediately
                magnetometer.takeMeasurement();
                lastMagTrigger = currentTime;
            } else if (currentTime - lastMagTrigger > 20) {
                // If too much time has passed, retrigger
                magnetometer.takeMeasurement();
                lastMagTrigger = currentTime;
            }
        }
        
        // Read gyroscope (fast, non-blocking)
        if (gyroInitialized) {
            gyroscope.readGyro(&last_gz);
        }
        
        // === RENDER MODE: Debug or Normal ===
        if (debugMode) {
            // Debug mode: Show magnetometer direction
            renderMagnetometerDebug(last_mx, last_my, last_mz);
            ledMatrix.setBuffer(particleBuffer);
        } else {
            // Normal mode: Particle simulation
            // Update particle physics
            updateParticles(last_ax, last_ay, last_az, last_mx, last_my, last_mz, last_gz);
            
            // Apply inter-particle forces to prevent clustering
            applyInterParticleForces();
            
            // Resolve hard collisions with elastic bounce
            resolveParticleCollisions();
            
            // Render particles to buffer
            renderParticles();
            
            // Update the LED matrix buffer
            ledMatrix.setBuffer(particleBuffer);
        }
    }
}

// ========== Display Particle Simulation ==========
// NOTE: This function is no longer needed! 
// Display refresh is now handled automatically by TCB0 timer interrupt.
// Keeping this function as a stub in case it's called elsewhere.
void displayParticleSimulation() {
    // Display refresh now handled automatically by timer interrupt
    // at 1kHz (refreshes one row every 1ms)
    // This gives us smooth multiplexing even during I2C operations!
}

// ========== Render Magnetometer Debug View ==========
// Displays magnetometer direction as an arrow on the LED matrix
void renderMagnetometerDebug(float mx, float my, float mz) {
    // Clear buffer
    for (int i = 0; i < 16; i++) {
        particleBuffer[i] = 0;
    }
    
    // === STEP 1: Apply axis mapping and rotation (same as physics) ===
    float mag_display_x, mag_display_y, mag_display_z;
    
    // Apply magnetometer axis mapping
    remapSensorAxes(mx, my, mz,
                    settings.mag_map_x, settings.mag_map_y, settings.mag_map_z,
                    &mag_display_x, &mag_display_y, &mag_display_z);
    
    // Apply magnetometer rotation offset (for angled mounting)
    if (settings.mag_rotation_angle != 0.0f) {
        float rotated_mx, rotated_my;
        rotate2D(mag_display_x, mag_display_y, settings.mag_rotation_angle, 
                 &rotated_mx, &rotated_my);
        mag_display_x = rotated_mx;
        mag_display_y = rotated_my;
    }
    
    // Apply smoothing (same as physics)
    if (!mag_smooth_initialized) {
        mag_smooth_x = mag_display_x;
        mag_smooth_y = mag_display_y;
        mag_smooth_z = mag_display_z;
        mag_smooth_initialized = true;
    } else {
        float alpha = settings.mag_smoothing;
        mag_smooth_x = alpha * mag_display_x + (1.0f - alpha) * mag_smooth_x;
        mag_smooth_y = alpha * mag_display_y + (1.0f - alpha) * mag_smooth_y;
        mag_smooth_z = alpha * mag_display_z + (1.0f - alpha) * mag_smooth_z;
    }
    
    mx = mag_smooth_x;
    my = mag_smooth_y;
    mz = mag_smooth_z;
    
    // === STEP 2: Calculate magnitude and direction ===
    float magStrength = sqrt(mx*mx + my*my + mz*mz);
    
    // Normalize direction
    float dirX = 0.0f;
    float dirY = 0.0f;
    if (magStrength > 0.01f) {
        dirX = mx / magStrength;
        dirY = my / magStrength;
    }
    
    // === STEP 3: Draw center point (origin) ===
    int centerX = 7;
    int centerY = 7;
    particleBuffer[centerY] |= (1 << (15 - centerX));
    particleBuffer[centerY] |= (1 << (15 - (centerX + 1)));
    particleBuffer[centerY + 1] |= (1 << (15 - centerX));
    particleBuffer[centerY + 1] |= (1 << (15 - (centerX + 1)));
    
    // === STEP 4: Draw arrow showing magnetic direction ===
    // Scale arrow length based on magnitude (longer = stronger field)
    float arrowLength = constrain(magStrength * 3.0f, 2.0f, 6.0f);
    
    // Draw line from center to arrow tip using Bresenham's algorithm
    int x0 = centerX;
    int y0 = centerY;
    int x1 = centerX + (int)(dirX * arrowLength);
    int y1 = centerY + (int)(dirY * arrowLength);
    
    // Clamp to display bounds
    x1 = constrain(x1, 0, 15);
    y1 = constrain(y1, 0, 15);
    
    // Bresenham's line algorithm
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    
    int x = x0;
    int y = y0;
    
    while (true) {
        // Set pixel
        if (x >= 0 && x < 16 && y >= 0 && y < 16) {
            particleBuffer[y] |= (1 << (15 - x));
        }
        
        if (x == x1 && y == y1) break;
        
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }
    
    // === STEP 5: Draw arrowhead ===
    // Calculate perpendicular direction for arrowhead
    float perpX = -dirY;  // Perpendicular to direction
    float perpY = dirX;
    
    // Arrowhead tips (2 pixels back, 1 pixel to each side)
    int tip1X = x1 - (int)(dirX * 2.0f) + (int)(perpX);
    int tip1Y = y1 - (int)(dirY * 2.0f) + (int)(perpY);
    int tip2X = x1 - (int)(dirX * 2.0f) - (int)(perpX);
    int tip2Y = y1 - (int)(dirY * 2.0f) - (int)(perpY);
    
    // Draw arrowhead lines
    if (tip1X >= 0 && tip1X < 16 && tip1Y >= 0 && tip1Y < 16) {
        particleBuffer[tip1Y] |= (1 << (15 - tip1X));
    }
    if (tip2X >= 0 && tip2X < 16 && tip2Y >= 0 && tip2Y < 16) {
        particleBuffer[tip2Y] |= (1 << (15 - tip2X));
    }
    
    // === STEP 6: Draw strength indicator (corners) ===
    // Light up corner pixels based on field strength
    int strengthPixels = constrain((int)(magStrength / 5.0f), 0, 4);
    
    // Top corners
    if (strengthPixels >= 1) {
        particleBuffer[0] |= (1 << 15);  // Top-left
        particleBuffer[0] |= (1 << 0);   // Top-right
    }
    // Bottom corners
    if (strengthPixels >= 2) {
        particleBuffer[15] |= (1 << 15); // Bottom-left
        particleBuffer[15] |= (1 << 0);  // Bottom-right
    }
    // Mid-edge pixels (more strength)
    if (strengthPixels >= 3) {
        particleBuffer[0] |= (1 << 7);   // Top-center
        particleBuffer[15] |= (1 << 7);  // Bottom-center
    }
    if (strengthPixels >= 4) {
        particleBuffer[7] |= (1 << 15);  // Left-center
        particleBuffer[7] |= (1 << 0);   // Right-center
    }
}

// ========== Helper: Print Axis Mapping ==========
const char* axisToString(AxisID axis) {
    switch (axis) {
        case AXIS_X: return "X";
        case AXIS_Y: return "Y";
        case AXIS_Z: return "Z";
        case AXIS_NONE: return "NONE";
        default: return "?";
    }
}

void printAxisMapping(const char* name, const AxisMapping& mapping) {
    Serial4.print("  ");
    Serial4.print(name);
    Serial4.print(": ");
    if (mapping.sign >= 0) Serial4.print("+");
    Serial4.print(axisToString(mapping.source));
    if (mapping.sign < 0) Serial4.print(" (inverted)");
    Serial4.println();
}

// ========== Print Current Settings ==========
void printSettings() {
    Serial4.println("\n========== CURRENT SETTINGS ==========");
    
    Serial4.println("\nAccelerometer Sensitivity:");
    Serial4.print("  ax_scale: "); Serial4.println(settings.accel_x_scale, 3);
    Serial4.print("  ay_scale: "); Serial4.println(settings.accel_y_scale, 3);
    Serial4.print("  az_scale: "); Serial4.println(settings.accel_z_scale, 3);
    
    Serial4.println("\nAccelerometer Axis Mapping (Sensor → Display):");
    printAxisMapping("Display X", settings.accel_map_x);
    printAxisMapping("Display Y", settings.accel_map_y);
    printAxisMapping("Display Z", settings.accel_map_z);
    
    Serial4.println("\nMagnetometer Sensitivity:");
    Serial4.print("  mx_scale: "); Serial4.println(settings.mag_x_scale, 3);
    Serial4.print("  my_scale: "); Serial4.println(settings.mag_y_scale, 3);
    Serial4.print("  mz_scale: "); Serial4.println(settings.mag_z_scale, 3);
    
    Serial4.println("\nMagnetometer Axis Mapping (Sensor → Display):");
    printAxisMapping("Display X", settings.mag_map_x);
    printAxisMapping("Display Y", settings.mag_map_y);
    printAxisMapping("Display Z", settings.mag_map_z);
    
    Serial4.println("\nMagnetometer Rotation Offset:");
    Serial4.print("  mag_rotation_angle: "); 
    Serial4.print(settings.mag_rotation_angle, 1);
    Serial4.println(" degrees");
    
    Serial4.println("\nMagnetometer Smoothing:");
    Serial4.print("  mag_smoothing: "); 
    Serial4.print(settings.mag_smoothing, 3);
    if (settings.mag_smoothing == 1.0f) {
        Serial4.println(" (no smoothing)");
    } else if (settings.mag_smoothing >= 0.5f) {
        Serial4.println(" (responsive)");
    } else if (settings.mag_smoothing >= 0.2f) {
        Serial4.println(" (balanced)");
    } else {
        Serial4.println(" (smooth)");
    }
    
    Serial4.println("\nGyroscope Sensitivity:");
    Serial4.print("  gz_scale: "); Serial4.println(settings.gyro_z_scale, 4);
    
    Serial4.println("\nPhysics Parameters:");
    Serial4.print("  damping: "); Serial4.print(settings.damping, 3);
    Serial4.println(" (air resistance)");
    Serial4.print("  mag_damping: "); Serial4.print(settings.mag_damping, 3);
    Serial4.println(" (magnetic drag)");
    Serial4.print("  bounce: "); Serial4.println(settings.bounce, 3);
    Serial4.print("  repulsion_strength: "); Serial4.println(settings.repulsion_strength, 3);
    Serial4.print("  repulsion_distance: "); Serial4.println(settings.repulsion_distance, 2);
    Serial4.print("  collision_radius: "); Serial4.println(settings.collision_radius, 2);
    
    Serial4.println("\n======================================");
    Serial4.println("Commands:");
    Serial4.println("  set <param> <value> - Set sensitivity/physics");
    Serial4.println("      Params: ax/ay/az_scale, mx/my/mz_scale");
    Serial4.println("              gz_scale, damping, mag_damping");
    Serial4.println("              mag_rotation_angle, mag_smoothing");
    Serial4.println("              bounce, repulsion_strength/distance");
    Serial4.println("      Example: set mag_rotation_angle 45");
    Serial4.println("               set mag_damping 0.9");
    Serial4.println("               set mag_smoothing 0.1");
    Serial4.println("\n  map <sensor> <display> <source> <sign>");
    Serial4.println("      Example: map accel x Y -1");
    Serial4.println("               (Display X = -Sensor Y)");
    Serial4.println("      Sensors: accel, mag");
    Serial4.println("      Display: x, y, z");
    Serial4.println("      Source: X, Y, Z");
    Serial4.println("      Sign: +1 or -1");
    Serial4.println("\n  Quick presets:");
    Serial4.println("      preset identity  - Reset to X→X, Y→Y, Z→Z");
    Serial4.println("      preset swap_xy   - Swap X and Y axes");
    Serial4.println("      preset flip_x    - Invert X axis");
    Serial4.println("      preset flip_y    - Invert Y axis");
    Serial4.println("\n  Type 'show' to display current settings");
    Serial4.println("  Type 'debug' to toggle magnetometer debug view");
    Serial4.println("======================================\n");
    Serial4.flush();
}

// ========== Process Serial Commands ==========
void processSerialCommands() {
    static char cmdBuffer[64];
    static int cmdIndex = 0;
    
    // Check if data is available
    while (Serial4.available()) {
        char c = Serial4.read();
        
        // Handle newline/carriage return
        if (c == '\n' || c == '\r') {
            if (cmdIndex > 0) {
                cmdBuffer[cmdIndex] = '\0';  // Null terminate
                
                // Parse command
                char* cmd = strtok(cmdBuffer, " ");
                
                if (cmd != NULL) {
                    // Show current settings
                    if (strcmp(cmd, "show") == 0) {
                        printSettings();
                    }
                    // Toggle debug mode
                    else if (strcmp(cmd, "debug") == 0) {
                        debugMode = !debugMode;
                        Serial4.print("[DEBUG] Mode: ");
                        Serial4.println(debugMode ? "ON (Magnetometer Visualization)" : "OFF (Particle Simulation)");
                        if (debugMode) {
                            Serial4.println("        Arrow shows magnetic field direction");
                            Serial4.println("        Center dot = origin");
                            Serial4.println("        Arrow length = field strength");
                            Serial4.println("        Corner LEDs = strength indicator");
                        }
                    }
                    // Map axis command: map <sensor> <display> <source> <sign>
                    else if (strcmp(cmd, "map") == 0) {
                        char* sensorStr = strtok(NULL, " ");   // "accel" or "mag"
                        char* displayStr = strtok(NULL, " ");  // "x", "y", or "z"
                        char* sourceStr = strtok(NULL, " ");   // "X", "Y", or "Z"
                        char* signStr = strtok(NULL, " ");     // "+1" or "-1"
                        
                        if (sensorStr && displayStr && sourceStr && signStr) {
                            // Parse source axis
                            AxisID source = AXIS_NONE;
                            if (strcasecmp(sourceStr, "X") == 0) source = AXIS_X;
                            else if (strcasecmp(sourceStr, "Y") == 0) source = AXIS_Y;
                            else if (strcasecmp(sourceStr, "Z") == 0) source = AXIS_Z;
                            else {
                                Serial4.println("[ERROR] Invalid source axis. Use X, Y, or Z");
                                cmdIndex = 0;
                                continue;
                            }
                            
                            // Parse sign
                            int8_t sign = atoi(signStr);
                            if (sign != 1 && sign != -1) {
                                Serial4.println("[ERROR] Sign must be +1 or -1");
                                cmdIndex = 0;
                                continue;
                            }
                            
                            // Determine which mapping to update
                            AxisMapping* targetMapping = nullptr;
                            bool isAccel = (strcasecmp(sensorStr, "accel") == 0);
                            bool isMag = (strcasecmp(sensorStr, "mag") == 0);
                            
                            if (!isAccel && !isMag) {
                                Serial4.println("[ERROR] Sensor must be 'accel' or 'mag'");
                                cmdIndex = 0;
                                continue;
                            }
                            
                            // Select the correct mapping based on sensor and display axis
                            if (strcasecmp(displayStr, "x") == 0) {
                                targetMapping = isAccel ? &settings.accel_map_x : &settings.mag_map_x;
                            } else if (strcasecmp(displayStr, "y") == 0) {
                                targetMapping = isAccel ? &settings.accel_map_y : &settings.mag_map_y;
                            } else if (strcasecmp(displayStr, "z") == 0) {
                                targetMapping = isAccel ? &settings.accel_map_z : &settings.mag_map_z;
                            } else {
                                Serial4.println("[ERROR] Display axis must be x, y, or z");
                                cmdIndex = 0;
                                continue;
                            }
                            
                            // Apply the mapping
                            targetMapping->source = source;
                            targetMapping->sign = sign;
                            
                            Serial4.print("[OK] ");
                            Serial4.print(sensorStr);
                            Serial4.print(" display ");
                            Serial4.print(displayStr);
                            Serial4.print(" = ");
                            if (sign > 0) Serial4.print("+");
                            Serial4.print("sensor ");
                            Serial4.println(sourceStr);
                        } else {
                            Serial4.println("[ERROR] Usage: map <sensor> <display> <source> <sign>");
                            Serial4.println("Example: map accel x Y -1");
                        }
                    }
                    // Preset command: preset <name>
                    else if (strcmp(cmd, "preset") == 0) {
                        char* presetName = strtok(NULL, " ");
                        
                        if (presetName != NULL) {
                            if (strcasecmp(presetName, "identity") == 0) {
                                // Reset to identity mapping
                                settings.accel_map_x = {AXIS_X, +1};
                                settings.accel_map_y = {AXIS_Y, +1};
                                settings.accel_map_z = {AXIS_Z, +1};
                                settings.mag_map_x = {AXIS_X, +1};
                                settings.mag_map_y = {AXIS_Y, +1};
                                settings.mag_map_z = {AXIS_Z, +1};
                                Serial4.println("[OK] Reset to identity mapping (X→X, Y→Y, Z→Z)");
                            }
                            else if (strcasecmp(presetName, "swap_xy") == 0) {
                                // Swap X and Y for both sensors
                                settings.accel_map_x = {AXIS_Y, +1};
                                settings.accel_map_y = {AXIS_X, +1};
                                settings.accel_map_z = {AXIS_Z, +1};
                                settings.mag_map_x = {AXIS_Y, +1};
                                settings.mag_map_y = {AXIS_X, +1};
                                settings.mag_map_z = {AXIS_Z, +1};
                                Serial4.println("[OK] Swapped X and Y axes");
                            }
                            else if (strcasecmp(presetName, "flip_x") == 0) {
                                // Invert X axis
                                settings.accel_map_x.sign = -settings.accel_map_x.sign;
                                settings.mag_map_x.sign = -settings.mag_map_x.sign;
                                Serial4.println("[OK] Flipped X axis");
                            }
                            else if (strcasecmp(presetName, "flip_y") == 0) {
                                // Invert Y axis
                                settings.accel_map_y.sign = -settings.accel_map_y.sign;
                                settings.mag_map_y.sign = -settings.mag_map_y.sign;
                                Serial4.println("[OK] Flipped Y axis");
                            }
                            else {
                                Serial4.println("[ERROR] Unknown preset. Available: identity, swap_xy, flip_x, flip_y");
                            }
                        } else {
                            Serial4.println("[ERROR] Usage: preset <name>");
                        }
                    }
                    // Set parameter
                    else if (strcmp(cmd, "set") == 0) {
                        char* param = strtok(NULL, " ");
                        char* valueStr = strtok(NULL, " ");
                        
                        if (param != NULL && valueStr != NULL) {
                            float value = atof(valueStr);
                            bool validParam = true;
                            
                            // Accelerometer parameters
                            if (strcmp(param, "ax_scale") == 0) {
                                settings.accel_x_scale = value;
                            } else if (strcmp(param, "ay_scale") == 0) {
                                settings.accel_y_scale = value;
                            } else if (strcmp(param, "az_scale") == 0) {
                                settings.accel_z_scale = value;
                            }
                            // Magnetometer parameters
                            else if (strcmp(param, "mx_scale") == 0) {
                                settings.mag_x_scale = value;
                            } else if (strcmp(param, "my_scale") == 0) {
                                settings.mag_y_scale = value;
                            } else if (strcmp(param, "mz_scale") == 0) {
                                settings.mag_z_scale = value;
                            } else if (strcmp(param, "mag_rotation_angle") == 0) {
                                settings.mag_rotation_angle = value;
                            } else if (strcmp(param, "mag_smoothing") == 0) {
                                settings.mag_smoothing = constrain(value, 0.0f, 1.0f);
                            }
                            // Gyroscope parameters
                            else if (strcmp(param, "gz_scale") == 0) {
                                settings.gyro_z_scale = value;
                            }
                            // Physics parameters
                            else if (strcmp(param, "damping") == 0) {
                                settings.damping = constrain(value, 0.0, 1.0);
                            } else if (strcmp(param, "mag_damping") == 0) {
                                settings.mag_damping = constrain(value, 0.0, 1.0);
                            } else if (strcmp(param, "bounce") == 0) {
                                settings.bounce = constrain(value, 0.0, 1.0);
                            } else if (strcmp(param, "repulsion_strength") == 0) {
                                settings.repulsion_strength = value;
                            } else if (strcmp(param, "repulsion_distance") == 0) {
                                settings.repulsion_distance = value;
                            } else if (strcmp(param, "collision_radius") == 0) {
                                settings.collision_radius = value;
                            } else {
                                validParam = false;
                                Serial4.print("[ERROR] Unknown parameter: ");
                                Serial4.println(param);
                            }
                            
                            if (validParam) {
                                Serial4.print("[OK] Set ");
                                Serial4.print(param);
                                Serial4.print(" = ");
                                Serial4.println(value, 4);
                            }
                        } else {
                            Serial4.println("[ERROR] Usage: set <param> <value>");
                        }
                    }
                    // Unknown command
                    else {
                        Serial4.print("[ERROR] Unknown command: ");
                        Serial4.println(cmd);
                        Serial4.println("Available commands: 'show', 'set <param> <value>'");
                    }
                }
                
                // Reset buffer
                cmdIndex = 0;
            }
        }
        // Add character to buffer
        else if (cmdIndex < 63) {
            cmdBuffer[cmdIndex++] = c;
        }
    }
}

// ========== Process Button Input ==========
void processButtonInput() {
    // Update button state
    ButtonPosition pos = button.update();
    
    // Parameter adjustment increments
    const float ACCEL_STEP = 0.02f;    // Gravity sensitivity adjustment
    const float DAMPING_STEP = 0.02f;   // Damping adjustment
    const float MAG_STEP = 0.01f;       // Magnetic sensitivity adjustment
    const float REPULSION_STEP = 0.1f;  // Repulsion strength adjustment
    
    // UP: Increase gravity sensitivity (more responsive to tilt)
    if (button.justPressed(BTN_UP)) {
        settings.accel_x_scale += ACCEL_STEP;
        settings.accel_y_scale += ACCEL_STEP;
        settings.accel_x_scale = constrain(settings.accel_x_scale, 0.01f, 0.5f);
        settings.accel_y_scale = constrain(settings.accel_y_scale, 0.01f, 0.5f);
        
        Serial4.print("[BTN] UP: Gravity↑ → ax=");
        Serial4.print(settings.accel_x_scale, 3);
        Serial4.print(" ay=");
        Serial4.println(settings.accel_y_scale, 3);
        
        // Flash top rows as feedback
        flashParameterFeedback(0, 100);
        flashParameterFeedback(1, 100);
    }
    
    // DOWN: Decrease gravity sensitivity (less responsive to tilt)
    else if (button.justPressed(BTN_DOWN)) {
        settings.accel_x_scale -= ACCEL_STEP;
        settings.accel_y_scale -= ACCEL_STEP;
        settings.accel_x_scale = constrain(settings.accel_x_scale, 0.01f, 0.5f);
        settings.accel_y_scale = constrain(settings.accel_y_scale, 0.01f, 0.5f);
        
        Serial4.print("[BTN] DOWN: Gravity↓ → ax=");
        Serial4.print(settings.accel_x_scale, 3);
        Serial4.print(" ay=");
        Serial4.println(settings.accel_y_scale, 3);
        
        // Flash bottom rows as feedback
        flashParameterFeedback(14, 100);
        flashParameterFeedback(15, 100);
    }
    
    // RIGHT: Increase damping (more viscous, slower motion)
    else if (button.justPressed(BTN_RIGHT)) {
        settings.damping += DAMPING_STEP;
        settings.damping = constrain(settings.damping, 0.5f, 0.99f);
        
        Serial4.print("[BTN] RIGHT: Damping↑ (more viscous) → ");
        Serial4.println(settings.damping, 3);
        
        // Flash right columns as feedback
        flashParameterFeedback(7, 100);
        flashParameterFeedback(8, 100);
    }
    
    // LEFT: Decrease damping (more fluid, faster motion)
    else if (button.justPressed(BTN_LEFT)) {
        settings.damping -= DAMPING_STEP;
        settings.damping = constrain(settings.damping, 0.5f, 0.99f);
        
        Serial4.print("[BTN] LEFT: Damping↓ (more fluid) → ");
        Serial4.println(settings.damping, 3);
        
        // Flash left columns as feedback
        flashParameterFeedback(7, 100);
        flashParameterFeedback(8, 100);
    }
    
    // PRESS: Cycle through physics presets
    else if (button.justPressed(BTN_PRESS)) {
        static int presetIndex = 0;
        presetIndex = (presetIndex + 1) % 4;  // 4 presets
        
        switch (presetIndex) {
            case 0:  // Default: Balanced
                settings.accel_x_scale = 0.15f;
                settings.accel_y_scale = 0.15f;
                settings.damping = 0.92f;
                settings.repulsion_strength = 0.5f;
                settings.bounce = 0.6f;
                Serial4.println("[BTN] PRESS: Preset 1 - BALANCED");
                break;
                
            case 1:  // Floaty: Low gravity, low damping
                settings.accel_x_scale = 0.08f;
                settings.accel_y_scale = 0.08f;
                settings.damping = 0.95f;
                settings.repulsion_strength = 0.3f;
                settings.bounce = 0.8f;
                Serial4.println("[BTN] PRESS: Preset 2 - FLOATY");
                break;
                
            case 2:  // Snappy: High gravity, medium damping
                settings.accel_x_scale = 0.25f;
                settings.accel_y_scale = 0.25f;
                settings.damping = 0.88f;
                settings.repulsion_strength = 0.7f;
                settings.bounce = 0.5f;
                Serial4.println("[BTN] PRESS: Preset 3 - SNAPPY");
                break;
                
            case 3:  // Chaotic: High gravity, low damping, high repulsion
                settings.accel_x_scale = 0.20f;
                settings.accel_y_scale = 0.20f;
                settings.damping = 0.85f;
                settings.repulsion_strength = 1.2f;
                settings.bounce = 0.7f;
                Serial4.println("[BTN] PRESS: Preset 4 - CHAOTIC");
                break;
        }
        
        Serial4.print("      Accel: ");
        Serial4.print(settings.accel_x_scale, 3);
        Serial4.print(" | Damping: ");
        Serial4.print(settings.damping, 3);
        Serial4.print(" | Repulsion: ");
        Serial4.println(settings.repulsion_strength, 2);
        
        // Flash center cross as feedback
        flashParameterFeedback(7, 150);
        flashParameterFeedback(8, 150);
    }
}

// ========== Flash Parameter Feedback ==========
// Briefly flashes a row on the LED matrix as visual feedback
void flashParameterFeedback(int row, int duration) {
    if (row < 0 || row >= 16) return;
    
    // Save current particle buffer
    uint16_t savedBuffer[16];
    for (int i = 0; i < 16; i++) {
        savedBuffer[i] = particleBuffer[i];
    }
    
    // Flash the specified row
    particleBuffer[row] = 0xFFFF;  // All LEDs on
    ledMatrix.setBuffer(particleBuffer);
    delay(duration);
    
    // Restore particle buffer
    for (int i = 0; i < 16; i++) {
        particleBuffer[i] = savedBuffer[i];
    }
    ledMatrix.setBuffer(particleBuffer);
}
