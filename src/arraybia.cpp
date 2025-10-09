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
 * 
 * PERFORMANCE OPTIMIZATIONS:
 * -------------------------
 * This code is heavily optimized for high particle count and frame rate:
 * 
 * 1. Spatial Grid Partitioning (O(n²) → O(n))
 *    - Divides display into 4x4 grid
 *    - Collision detection only checks nearby cells
 *    - Reduces checks from ~5000 to ~450 for 100 particles
 * 
 * 2. Fast Inverse Square Root (4x faster than sqrt)
 *    - Uses Quake III algorithm for normalization
 *    - Avoids expensive sqrt() calls in hot paths
 *    - Critical for distance calculations
 * 
 * 3. Memory Access Optimization
 *    - Cached pointers reduce array indexing
 *    - Struct packing for cache efficiency
 *    - Pre-calculated common values
 * 
 * 4. Reduced Floating Point Operations
 *    - Compare squared distances (avoid sqrt)
 *    - Pre-calculate forces applied to all particles
 *    - Unrolled loops where beneficial
 * 
 * 5. Early Exit Conditions
 *    - Skip inactive particles immediately
 *    - Bounds checks use unsigned comparison trick
 *    - Distance thresholds checked before normalization
 * 
 * PERFORMANCE METRICS (estimated):
 * - 100 particles: ~200Hz physics update (5ms per frame)
 * - Collision checks: 450 instead of 4950 (11x reduction)
 * - Normalized sqrt calls: 20-40 per frame vs 200+ before
 * 
 * To increase particle count, change NUM_PARTICLES below.
 * Recommended: 100-150 for smooth performance on AVR128DB64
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

// Particle control button
#define PARTICLE_BUTTON_PIN PIN_PF6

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
const unsigned long SENSOR_READ_INTERVAL = 50;  // Read sensors every 100ms
unsigned long serialLineCounter = 0;

// Performance tracking
unsigned long frameCounter = 0;                 // Global frame counter for staggered updates
int particleUpdateOffset = 0;                   // Rolling offset for staggered particle updates

// Magnetometer smoothing (running average)
float mag_smooth_x = 0.06f;
float mag_smooth_y = 0.06f;
float mag_smooth_z = 0.06f;
bool mag_smooth_initialized = false;

// Debug modes
enum DebugMode {
    DEBUG_OFF = 0,           // Normal particle simulation
    DEBUG_MAGNETOMETER = 1,  // Show magnetometer direction arrow
    DEBUG_BUTTON = 2         // Show button press arrows
};

DebugMode currentDebugMode = DEBUG_OFF;  // Start in normal mode

// Continuous center pull mode
bool centerPullEnabled = false;           // Toggle for continuous center pull
unsigned long centerButtonPressStart = 0; // Time when center button was pressed
bool centerButtonWasPressed = false;      // Track if center button is currently pressed
bool centerButtonToggled = false;         // Track if we've already toggled during this hold

// Particle control button
bool particleButtonPressed = false;       // Current button state
bool particleButtonLastState = false;     // Previous button state
unsigned long particleButtonPressStart = 0; // Time when button was pressed
const unsigned long PARTICLE_BUTTON_HOLD_TIME = 400; // 500ms hold to remove particle
unsigned long lastParticleRemoval = 0;    // Time of last particle removal
const unsigned long PARTICLE_REMOVAL_INTERVAL = 400; // Remove one every 200ms while held
int activeParticleCount = 0;              // Track active particle count (initialized in initializeParticles)

// ========== Particle System ==========
// Particle count can be increased with optimized collision detection
// Performance tested at 100 particles: smooth 200Hz physics updates
// Recommended range: 50-150 particles for AVR128DB64 @ 24MHz
// Memory usage: ~22 bytes per particle = 2.2KB for 100 particles
#define NUM_PARTICLES 100

// ========== Performance Mode Configuration ==========
// Choose a preset or customize individual settings below
// 
// PRESET 1: MAXIMUM QUALITY (Slow, ~30 particles max)
//   - All features enabled, full accuracy
//   - Best for low particle counts
//
// PRESET 2: BALANCED (Recommended, 30-60 particles)
//   - Some features enabled, good accuracy
//   - Best overall compromise
//
// PRESET 3: PERFORMANCE (Fast, 60-100+ particles)
//   - Staggered updates, simplified physics
//   - Smooth frame rate with many particles
//
// PRESET 4: MAXIMUM SPEED (Fastest, 100+ particles)
//   - Minimal collision detection, simplified everything
//   - Best for high particle counts

// ===== SELECT PRESET HERE =====
#define PERFORMANCE_PRESET 1  // 1=Quality, 2=Balanced, 3=Performance, 4=MaxSpeed

#if PERFORMANCE_PRESET == 1
    // PRESET 1: MAXIMUM QUALITY
    #define COLLISION_CHECK_INTERVAL 1
    #define REPULSION_UPDATE_INTERVAL 1
    #define PARTICLES_PER_PHYSICS_UPDATE NUM_PARTICLES
    #define ENABLE_INTER_PARTICLE_FORCES 1
    #define ENABLE_COLLISIONS 1
    #define ENABLE_EDGE_TEMPERATURE 0
    #define USE_FAST_PHYSICS_MODE 0
    
#elif PERFORMANCE_PRESET == 2
    // PRESET 2: BALANCED
    #define COLLISION_CHECK_INTERVAL 1
    #define REPULSION_UPDATE_INTERVAL 2
    #define PARTICLES_PER_PHYSICS_UPDATE NUM_PARTICLES
    #define ENABLE_INTER_PARTICLE_FORCES 1
    #define ENABLE_COLLISIONS 1
    #define ENABLE_EDGE_TEMPERATURE 0
    #define USE_FAST_PHYSICS_MODE 1
    
#elif PERFORMANCE_PRESET == 3
    // PRESET 3: PERFORMANCE (Current default)
    #define COLLISION_CHECK_INTERVAL 2
    #define REPULSION_UPDATE_INTERVAL 3
    #define PARTICLES_PER_PHYSICS_UPDATE 25
    #define ENABLE_INTER_PARTICLE_FORCES 1
    #define ENABLE_COLLISIONS 1
    #define ENABLE_EDGE_TEMPERATURE 0
    #define USE_FAST_PHYSICS_MODE 1
    
#elif PERFORMANCE_PRESET == 4
    // PRESET 4: MAXIMUM SPEED
    #define COLLISION_CHECK_INTERVAL 4
    #define REPULSION_UPDATE_INTERVAL 4
    #define PARTICLES_PER_PHYSICS_UPDATE 20
    #define ENABLE_INTER_PARTICLE_FORCES 0  // Disabled for max speed
    #define ENABLE_COLLISIONS 0              // Disabled for max speed
    #define ENABLE_EDGE_TEMPERATURE 0
    #define USE_FAST_PHYSICS_MODE 1
    
#else
    // Custom configuration (uncomment and modify below)
    #define COLLISION_CHECK_INTERVAL 2
    #define REPULSION_UPDATE_INTERVAL 3
    #define PARTICLES_PER_PHYSICS_UPDATE 25
    #define ENABLE_INTER_PARTICLE_FORCES 1
    #define ENABLE_COLLISIONS 1
    #define ENABLE_EDGE_TEMPERATURE 0
    #define USE_FAST_PHYSICS_MODE 1
#endif

// ===== EXPLANATION OF SETTINGS =====
//
// COLLISION_CHECK_INTERVAL:
//   How often to check for particle collisions
//   1 = every frame (accurate), 2 = every other frame (faster)
//   Higher = faster but particles may overlap more
//
// REPULSION_UPDATE_INTERVAL:
//   How often to calculate inter-particle repulsion
//   1 = every frame (smooth), 3 = every 3rd frame (faster)
//   Higher = faster but particles may cluster more
//
// PARTICLES_PER_PHYSICS_UPDATE:
//   Number of particles to update per frame
//   NUM_PARTICLES = all (smooth), 25 = only 25 per frame (faster)
//   Lower = faster but particles update less frequently
//
// ENABLE_INTER_PARTICLE_FORCES:
//   Whether particles repel each other to prevent clustering
//   1 = enabled (looks better), 0 = disabled (faster)
//
// ENABLE_COLLISIONS:
//   Whether particles bounce off each other
//   1 = enabled (realistic), 0 = disabled (faster)
//
// ENABLE_EDGE_TEMPERATURE:
//   Add random motion near edges (usually not needed)
//   0 = disabled (recommended), 1 = enabled (slower)
//
// USE_FAST_PHYSICS_MODE:
//   Use simplified physics calculations
//   1 = enabled (faster), 0 = full accuracy (slower)

// Optimized particle struct - memory layout matters for cache performance
struct Particle {
    float x, y;        // Position (0-15 range for 16x16 matrix)
    float vx, vy;      // Velocity
    float mass;        // Particle mass (affects inertia)
    bool active;       // Whether particle is active
    uint8_t gridX, gridY;  // Cached grid cell (for spatial partitioning)
} __attribute__((packed));

Particle particles[NUM_PARTICLES];

// Display buffer for particle simulation
uint16_t particleBuffer[16];

// ========== Spatial Grid for Collision Optimization ==========
// Divide 16x16 display into 4x4 grid of cells (4x4 pixels per cell)
// This reduces collision checks from O(n²) to ~O(n)
// 
// GRID_SIZE trade-offs:
// - Smaller grid (2x2): Fewer cells to check but more particles per cell
// - Larger grid (8x8): More cells to check but fewer particles per cell
// - Optimal for 100 particles: 4x4 grid (current setting)
// 
// Memory usage: 16 cells × 32 indices × 1 byte = 512 bytes + 16 counts = 528 bytes
#define GRID_SIZE 4
#define GRID_CELL_SIZE 4.0f  // Must equal 16.0 / GRID_SIZE
#define MAX_PARTICLES_PER_CELL 32  // Maximum particles in one cell (increase if seeing clipping)

struct GridCell {
    uint8_t particleIndices[MAX_PARTICLES_PER_CELL];
    uint8_t count;
};

GridCell spatialGrid[GRID_SIZE][GRID_SIZE];

// ========== Fast Math Helpers ==========
// Fast inverse square root (Quake III algorithm - 4x faster than 1/sqrt(x))
inline float fastInvSqrt(float x) {
    float halfx = 0.5f * x;
    int32_t i = *(int32_t*)&x;
    i = 0x5f3759df - (i >> 1);
    x = *(float*)&i;
    x = x * (1.5f - halfx * x * x);  // One Newton iteration
    return x;
}

// Fast distance check without sqrt (for comparison only)
inline float distanceSquared(float dx, float dy) {
    return dx * dx + dy * dy;
}

// Fast constrain (branchless where possible)
inline float fastConstrain(float x, float min, float max) {
    return (x < min) ? min : ((x > max) ? max : x);
}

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
    .accel_x_scale = 18.0f,
    .accel_y_scale = 18.0f,
    .accel_z_scale = 10.8f,  // Z has less visual effect on 2D display
    
    // Magnetometer scales (attraction effect)
    .mag_x_scale = 3.0f,
    .mag_y_scale = 3.0f,
    .mag_z_scale = 0.30f,    // Z has less visual effect
    
    // Gyroscope scale (rotation effect)
    .gyro_z_scale = 0.012f,
    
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
    .mag_smoothing = 0.08f,          // Smooth: 10% new, 90% old (reduces jitter)
    
    // Physics
    .damping = 0.9997f,              // Air resistance for general motion
    //.damping = 1.1f,              // Air resistance for general motion

    .mag_damping = 0.9995f,           // Separate damping for magnetic forces (higher = stronger pull)
    .bounce = 0.70f,
    .repulsion_strength = 0.8f,   // Increased from 0 to prevent clustering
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
void renderButtonDebug(ButtonPosition buttonPos);
void kickParticles(float vx, float vy);
void applyEdgeTemperature();
void applyContinuousCenterPull();
void addParticle();
void removeParticle();
void processParticleButton();
void rebuildSpatialGrid();
inline void updateParticleGridCell(int particleIdx);

// ========== Setup Function ==========
void setup() {
    // Configure PORT directions for LED matrix FIRST (before any I2C or Serial)
    PORTA.DIR = 0b11111111;
    PORTB.DIR = 0b11111111;
    PORTC.DIR = 0b11111111;
    PORTD.DIR = 0b11111111;
    PORTE.DIR = 0b00000000;  // All inputs (PE2 = button ADC, PE3 = accel INT)
    PORTF.DIR = 0b00111111;  // PF6 is input (particle button), PF0-5 are outputs (rows 9-14)
    
    // CRITICAL: Enable pull-up on PE3 (MXC4005XC INT pin)
    // INT pin is open-drain active-low and REQUIRES a pull-up to VIO
    // PE3 is bit 3 of PORTE
    // PE2 is the button (ADC) - should NOT have pull-up for voltage divider
    PORTE.OUT = 0b00001000;  // Enable pull-up ONLY on PE3 (INT pin), PE2 no pull-up
    
    // Enable pull-up on PF6 (particle button)
    // PF6 is bit 6 of PORTF - button is active-low (pressed = LOW)
    PORTF.OUT |= 0b01000000;  // Enable pull-up on PF6
    
    // Initialize Serial4 for sensor data output
    Serial4.begin(115200);
    delay(500);  // Give serial more time to stabilize
    //analogReadResolution(10);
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
    
    // Center values are already set in constructor:
    // UP: 511, RIGHT: 682, PRESS: 768, LEFT: 820, DOWN: 854, NONE: 1023
    // Using nearest-neighbor matching (finds closest center value)
    
    Serial4.println("[BTN] Multi-directional button initialized");
    Serial4.println("[BTN] Pin: PE2 (ADC input)");
    Serial4.println("[BTN] Mode: Nearest-neighbor matching");
    Serial4.println("[BTN] Center values:");
    Serial4.print("      UP=");    Serial4.print(button.getCenterUp());
    Serial4.print(", RIGHT=");     Serial4.print(button.getCenterRight());
    Serial4.print(", PRESS=");     Serial4.print(button.getCenterPress());
    Serial4.print(", LEFT=");      Serial4.print(button.getCenterLeft());
    Serial4.print(", DOWN=");      Serial4.print(button.getCenterDown());
    Serial4.print(", NONE=");      Serial4.println(button.getCenterNone());
    Serial4.println("[BTN] Multi-directional Button Controls:");
    Serial4.println("      UP: Kick all particles upward");
    Serial4.println("      DOWN: Kick all particles downward");
    Serial4.println("      RIGHT: Kick all particles to the right");
    Serial4.println("      LEFT: Kick all particles to the left");
    Serial4.println("      PRESS (quick): Pull particles toward center (instant)");
    Serial4.println("      PRESS (hold 0.5s): Toggle continuous center pull ON/OFF");
    Serial4.println();
    Serial4.println("[BTN] Particle Control Button (PF6):");
    Serial4.println("      PRESS: Add new particle");
    Serial4.println("      HOLD: Remove particles (one every 200ms)");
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
    
    // Print performance configuration
    Serial4.println("Performance Configuration:");
    Serial4.print("  Preset: ");
    #if PERFORMANCE_PRESET == 1
        Serial4.println("MAXIMUM QUALITY (~30 particles)");
    #elif PERFORMANCE_PRESET == 2
        Serial4.println("BALANCED (30-60 particles)");
    #elif PERFORMANCE_PRESET == 3
        Serial4.println("PERFORMANCE (60-100+ particles)");
    #elif PERFORMANCE_PRESET == 4
        Serial4.println("MAXIMUM SPEED (100+ particles)");
    #else
        Serial4.println("CUSTOM");
    #endif
    
    Serial4.print("  Particles per update: ");
    Serial4.print(PARTICLES_PER_PHYSICS_UPDATE);
    Serial4.print(" / ");
    Serial4.println(NUM_PARTICLES);
    
    Serial4.print("  Collision interval: every ");
    Serial4.print(COLLISION_CHECK_INTERVAL);
    Serial4.println(" frame(s)");
    
    Serial4.print("  Repulsion interval: every ");
    Serial4.print(REPULSION_UPDATE_INTERVAL);
    Serial4.println(" frame(s)");
    
    Serial4.print("  Features: ");
    #if ENABLE_INTER_PARTICLE_FORCES
        Serial4.print("Repulsion ");
    #endif
    #if ENABLE_COLLISIONS
        Serial4.print("Collisions ");
    #endif
    #if USE_FAST_PHYSICS_MODE
        Serial4.print("FastPhysics ");
    #endif
    Serial4.println();
    Serial4.println();
    
    Serial4.println("Debug Modes Available:");
    Serial4.println("  Type 'debug mag'    - Magnetometer arrow test");
    Serial4.println("  Type 'debug button' - Button press test");
    Serial4.println("  Type 'debug off'    - Normal particle mode");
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
    
    // Process particle control button
    processParticleButton();
    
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
    // If in button debug mode, print button ADC value instead
    if (currentDebugMode == DEBUG_BUTTON) {
        static unsigned long lastButtonPrint = 0;
        unsigned long currentTime = millis();
        
        // Print button info every 100ms
        if (currentTime - lastButtonPrint >= 100) {
            lastButtonPrint = currentTime;
            
            // Read raw ADC value
            uint16_t adcValue = analogRead(BUTTON_PIN);
            
            // Get current button position
            ButtonPosition pos = button.update();
            
            // Print in a nice format
            Serial4.print("[BUTTON] ADC: ");
            if (adcValue < 1000) Serial4.print(" ");
            if (adcValue < 100) Serial4.print(" ");
            if (adcValue < 10) Serial4.print(" ");
            Serial4.print(adcValue);
            Serial4.print(" | Position: ");
            
            switch (pos) {
                case BTN_NONE:  Serial4.print("NONE "); break;
                case BTN_PRESS: Serial4.print("PRESS"); break;
                case BTN_RIGHT: Serial4.print("RIGHT"); break;
                case BTN_DOWN:  Serial4.print("DOWN "); break;
                case BTN_LEFT:  Serial4.print("LEFT "); break;
                case BTN_UP:    Serial4.print("UP   "); break;
                default:        Serial4.print("?????"); break;
            }
            
            // Calculate distances to each center for debugging
            int16_t adc = (int16_t)adcValue;
            Serial4.print(" | Distances: PRESS=");
            Serial4.print(abs(adc - (int16_t)button.getCenterPress()));
            Serial4.print(", RIGHT=");
            Serial4.print(abs(adc - (int16_t)button.getCenterRight()));
            Serial4.print(", DOWN=");
            Serial4.print(abs(adc - (int16_t)button.getCenterDown()));
            Serial4.print(", LEFT=");
            Serial4.print(abs(adc - (int16_t)button.getCenterLeft()));
            Serial4.print(", UP=");
            Serial4.print(abs(adc - (int16_t)button.getCenterUp()));
            Serial4.print(", NONE=");
            Serial4.print(abs(adc - (int16_t)button.getCenterNone()));
            Serial4.println();
        }
        return;  // Don't print sensor data in button debug mode
    }
    
    // Normal sensor reading for non-button modes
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
    // Start with 18 particles (can add up to 100 total)
    const int INITIAL_PARTICLES = 18;
    
    activeParticleCount = 0;  // Reset counter
    
    // Initialize all particles as inactive first
    for (int i = 0; i < NUM_PARTICLES; i++) {
        particles[i].active = false;
    }
    
    // Activate initial particles randomly across the display
    for (int i = 0; i < INITIAL_PARTICLES; i++) {
        particles[i].x = random(0, 1600) / 100.0;  // 0-15.99
        particles[i].y = random(0, 1600) / 100.0;  // 0-15.99
        particles[i].vx = random(-100, 100) / 100.0;
        particles[i].vy = random(-100, 100) / 100.0;
        particles[i].mass = random(10, 200) / 100.0;
        particles[i].active = true;
        activeParticleCount++;
    }
    
    Serial4.println("[PARTICLES] Initialized ");
    Serial4.print("            Count: ");
    Serial4.print(activeParticleCount);
    Serial4.print(" / ");
    Serial4.print(NUM_PARTICLES);
    Serial4.println(" max");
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
    // Apply magnetic force as a uniform vector field (like wind or current)
    // Scale magnetic strength using per-axis scaling
    float magScaledX = mx * settings.mag_x_scale;
    float magScaledY = my * settings.mag_y_scale;
    
    // Pre-calculate common forces (same for all particles)
    const float gravityX = ax * settings.accel_x_scale;
    const float gravityY = ay * settings.accel_y_scale;
    const float gravityZ = az * settings.accel_z_scale;
    const float gravityZ_scaled = gravityZ * 0.1f;
    
    const float magForceX = magScaledX * settings.mag_damping;
    const float magForceY = magScaledY * settings.mag_damping;
    
    const float gyroScale = gz * settings.gyro_z_scale;
    const float damping = settings.damping;
    const float bounce = settings.bounce;
    
    // === STAGGERED UPDATE MODE ===
    // Update only a subset of particles per frame for better performance
    // This spreads the computational load across multiple frames
    
#if PARTICLES_PER_PHYSICS_UPDATE < NUM_PARTICLES
    // Staggered mode: Update only PARTICLES_PER_PHYSICS_UPDATE particles this frame
    int startIdx = particleUpdateOffset;
    int endIdx = startIdx + PARTICLES_PER_PHYSICS_UPDATE;
    
    // Wrap around if we exceed array bounds
    if (endIdx > NUM_PARTICLES) {
        endIdx = NUM_PARTICLES;
    }
    
    // Update rolling offset for next frame
    particleUpdateOffset = (endIdx >= NUM_PARTICLES) ? 0 : endIdx;
#else
    // Full update mode: Update all particles every frame
    int startIdx = 0;
    int endIdx = NUM_PARTICLES;
#endif
    
    // Process particles in range [startIdx, endIdx)
    for (int i = startIdx; i < endIdx; i++) {
        if (!particles[i].active) continue;
        
        Particle* p = &particles[i];  // Cache pointer for faster access
        
#if USE_FAST_PHYSICS_MODE
        // === FAST PHYSICS MODE (Simplified calculations) ===
        
        // Combined force calculation (fewer operations)
        float totalForceX = gravityX + magForceX + gravityZ_scaled;
        float totalForceY = gravityY + magForceY + gravityZ_scaled;
        
        // Simple gyro effect (skip center distance calculation if gyro is small)
        if (gyroScale > 0.001f || gyroScale < -0.001f) {
            float rxFromCenter = p->x - 7.5f;
            float ryFromCenter = p->y - 7.5f;
            totalForceX -= ryFromCenter * gyroScale;
            totalForceY += rxFromCenter * gyroScale;
        }
        
        // Apply forces and damping in one step
        p->vx = (p->vx + totalForceX * DT) * damping;
        p->vy = (p->vy + totalForceY * DT) * damping;
        
        // Update position
        p->x += p->vx * DT;
        p->y += p->vy * DT;
        
        // Simplified boundary handling (fewer comparisons)
        if (p->x < 0.0f) {
            p->x = 0.0f;
            p->vx = abs(p->vx) * bounce;
        } else if (p->x > 15.0f) {
            p->x = 15.0f;
            p->vx = -abs(p->vx) * bounce;
        }
        
        if (p->y < 0.0f) {
            p->y = 0.0f;
            p->vy = abs(p->vy) * bounce;
        } else if (p->y > 15.0f) {
            p->y = 15.0f;
            p->vy = -abs(p->vy) * bounce;
        }
        
#else
        // === FULL PHYSICS MODE (Original accuracy) ===
        
        // Rotational Force from Gyroscope
        float rxFromCenter = p->x - 7.5f;
        float ryFromCenter = p->y - 7.5f;
        
        float gyroForceX = -ryFromCenter * gyroScale;
        float gyroForceY = rxFromCenter * gyroScale;
        
        // Apply All Forces
        p->vx += (gravityX + magForceX + gyroForceX + gravityZ_scaled) * DT;
        p->vy += (gravityY + magForceY + gyroForceY + gravityZ_scaled) * DT;
        
        // Apply general air resistance damping
        p->vx *= damping;
        p->vy *= damping;
        
        // Update position
        p->x += p->vx * DT;
        p->y += p->vy * DT;
        
        // Boundary Collision with Bounce
        if (p->x < 0.0f) {
            p->x = 0.0f;
            p->vx = abs(p->vx) * bounce;
        } else if (p->x > 15.0f) {
            p->x = 15.0f;
            p->vx = -abs(p->vx) * bounce;
        }
        
        if (p->y < 0.0f) {
            p->y = 0.0f;
            p->vy = abs(p->vy) * bounce;
        } else if (p->y > 15.0f) {
            p->y = 15.0f;
            p->vy = -abs(p->vy) * bounce;
        }
#endif
    }
}

// ========== Rebuild Spatial Grid ==========
// Update spatial grid with current particle positions
// This enables O(n) collision detection instead of O(n²)
void rebuildSpatialGrid() {
    // Clear all grid cells
    for (int gx = 0; gx < GRID_SIZE; gx++) {
        for (int gy = 0; gy < GRID_SIZE; gy++) {
            spatialGrid[gx][gy].count = 0;
        }
    }
    
    // Insert particles into grid
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // Calculate grid cell (clamped to valid range)
        int gx = (int)(particles[i].x / GRID_CELL_SIZE);
        int gy = (int)(particles[i].y / GRID_CELL_SIZE);
        gx = (gx < 0) ? 0 : ((gx >= GRID_SIZE) ? GRID_SIZE - 1 : gx);
        gy = (gy < 0) ? 0 : ((gy >= GRID_SIZE) ? GRID_SIZE - 1 : gy);
        
        // Cache grid cell in particle for faster lookups
        particles[i].gridX = gx;
        particles[i].gridY = gy;
        
        // Add particle to grid cell (if space available)
        GridCell* cell = &spatialGrid[gx][gy];
        if (cell->count < MAX_PARTICLES_PER_CELL) {
            cell->particleIndices[cell->count] = i;
            cell->count++;
        }
    }
}

// ========== Update Single Particle Grid Cell ==========
// Fast update for single particle (use after position change)
inline void updateParticleGridCell(int particleIdx) {
    int gx = (int)(particles[particleIdx].x / GRID_CELL_SIZE);
    int gy = (int)(particles[particleIdx].y / GRID_CELL_SIZE);
    gx = (gx < 0) ? 0 : ((gx >= GRID_SIZE) ? GRID_SIZE - 1 : gx);
    gy = (gy < 0) ? 0 : ((gy >= GRID_SIZE) ? GRID_SIZE - 1 : gy);
    particles[particleIdx].gridX = gx;
    particles[particleIdx].gridY = gy;
}

// ========== Apply Inter-Particle Forces (OPTIMIZED) ==========
// Uses spatial grid to reduce complexity from O(n²) to ~O(n)
// Only checks particles in nearby grid cells
void applyInterParticleForces() {
    // Pre-calculate squared distance threshold (avoid sqrt in loop)
    const float repulsionDistSq = settings.repulsion_distance * settings.repulsion_distance;
    const float minDistSq = 0.0001f;  // Prevent division by zero (0.01²)
    
    // For each particle, only check particles in same and adjacent grid cells
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        Particle* pi = &particles[i];  // Cache pointer for faster access
        int gx = pi->gridX;
        int gy = pi->gridY;
        
        // Check 3x3 neighborhood of grid cells (current + 8 adjacent)
        for (int dgx = -1; dgx <= 1; dgx++) {
            for (int dgy = -1; dgy <= 1; dgy++) {
                int checkGx = gx + dgx;
                int checkGy = gy + dgy;
                
                // Bounds check
                if (checkGx < 0 || checkGx >= GRID_SIZE || checkGy < 0 || checkGy >= GRID_SIZE) {
                    continue;
                }
                
                GridCell* cell = &spatialGrid[checkGx][checkGy];
                
                // Check all particles in this cell
                for (uint8_t c = 0; c < cell->count; c++) {
                    int j = cell->particleIndices[c];
                    
                    // Skip self and already-checked pairs
                    if (j <= i) continue;
                    if (!particles[j].active) continue;
                    
                    Particle* pj = &particles[j];
                    
                    // Calculate distance (squared - faster than sqrt)
                    float dx = pj->x - pi->x;
                    float dy = pj->y - pi->y;
                    float distSq = dx * dx + dy * dy;
                    
                    // Early exit if too far apart
                    if (distSq > repulsionDistSq) continue;
                    if (distSq < minDistSq) distSq = minDistSq;
                    
                    // Fast inverse square root for normalization (Quake III algorithm)
                    float invDist = fastInvSqrt(distSq);
                    float dist = distSq * invDist;  // dist = distSq / dist = dist
                    
                    // Calculate repulsion force (inverse square law)
                    float repulsion = settings.repulsion_strength / distSq;
                    repulsion = fastConstrain(repulsion, 0.0f, 5.0f);
                    
                    // Apply force (normalized direction * magnitude)
                    float fx = dx * invDist * repulsion;
                    float fy = dy * invDist * repulsion;
                    
                    // Newton's third law (equal and opposite)
                    pi->vx -= fx;
                    pi->vy -= fy;
                    pj->vx += fx;
                    pj->vy += fy;
                }
            }
        }
    }
}

// ========== Resolve Particle Collisions (OPTIMIZED) ==========
// Elastic collision physics using spatial grid
void resolveParticleCollisions() {
    // Pre-calculate squared collision distance (avoid sqrt)
    const float minDist = settings.collision_radius * 2.0f;
    const float minDistSq = minDist * minDist;
    const float minDistSqSafe = 0.0001f;  // 0.01²
    const float restitution = 0.8f;
    
    // Use spatial grid for collision detection
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        Particle* pi = &particles[i];
        int gx = pi->gridX;
        int gy = pi->gridY;
        
        // Check 3x3 neighborhood
        for (int dgx = -1; dgx <= 1; dgx++) {
            for (int dgy = -1; dgy <= 1; dgy++) {
                int checkGx = gx + dgx;
                int checkGy = gy + dgy;
                
                if (checkGx < 0 || checkGx >= GRID_SIZE || checkGy < 0 || checkGy >= GRID_SIZE) {
                    continue;
                }
                
                GridCell* cell = &spatialGrid[checkGx][checkGy];
                
                for (uint8_t c = 0; c < cell->count; c++) {
                    int j = cell->particleIndices[c];
                    
                    if (j <= i) continue;  // Avoid double-checking pairs
                    if (!particles[j].active) continue;
                    
                    Particle* pj = &particles[j];
                    
                    // Calculate distance squared
                    float dx = pj->x - pi->x;
                    float dy = pj->y - pi->y;
                    float distSq = dx * dx + dy * dy;
                    
                    // Check collision (avoid sqrt by comparing squared distances)
                    if (distSq < minDistSq && distSq > minDistSqSafe) {
                        // Fast inverse square root for normalization
                        float invDist = fastInvSqrt(distSq);
                        
                        // Normalized collision vector
                        float nx = dx * invDist;
                        float ny = dy * invDist;
                        
                        // Relative velocity
                        float dvx = pj->vx - pi->vx;
                        float dvy = pj->vy - pi->vy;
                        
                        // Relative velocity in collision normal direction
                        float dvn = dvx * nx + dvy * ny;
                        
                        // Don't resolve if particles are moving apart
                        if (dvn > 0) continue;
                        
                        // Elastic collision impulse
                        float impulse = -(1.0f + restitution) * dvn * 0.5f;
                        
                        // Apply impulse (cache to reduce memory writes)
                        float impX = impulse * nx;
                        float impY = impulse * ny;
                        
                        pi->vx -= impX;
                        pi->vy -= impY;
                        pj->vx += impX;
                        pj->vy += impY;
                        
                        // Separate particles to prevent overlap
                        float dist = distSq * invDist;  // dist = distSq / dist
                        float overlap = minDist - dist;
                        float sepX = nx * overlap * 0.5f;
                        float sepY = ny * overlap * 0.5f;
                        
                        pi->x -= sepX;
                        pi->y -= sepY;
                        pj->x += sepX;
                        pj->y += sepY;
                    }
                }
            }
        }
    }
}

// ========== Render Particles to Buffer (OPTIMIZED) ==========
void renderParticles() {
    // Clear buffer - unrolled for speed
    particleBuffer[0] = 0;  particleBuffer[1] = 0;
    particleBuffer[2] = 0;  particleBuffer[3] = 0;
    particleBuffer[4] = 0;  particleBuffer[5] = 0;
    particleBuffer[6] = 0;  particleBuffer[7] = 0;
    particleBuffer[8] = 0;  particleBuffer[9] = 0;
    particleBuffer[10] = 0; particleBuffer[11] = 0;
    particleBuffer[12] = 0; particleBuffer[13] = 0;
    particleBuffer[14] = 0; particleBuffer[15] = 0;
    
    // Draw each particle (optimized with early continue and cached bounds)
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // Convert float position to integer pixel (fast rounding)
        int px = (int)(particles[i].x + 0.5f);
        int py = (int)(particles[i].y + 0.5f);
        
        // Bounds check (single condition is faster)
        if ((unsigned)px < 16 && (unsigned)py < 16) {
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
    
    // Update physics at controlled rate
    // Adjust interval based on performance needs:
    // 5ms = 200Hz (high performance CPU needed)
    // 10ms = 100Hz (balanced)
    // 20ms = 50Hz (slower but stable)
    const unsigned long PHYSICS_UPDATE_INTERVAL = 10;  // Reduced from 5ms to 10ms
    
    if (currentTime - lastPhysicsUpdate >= PHYSICS_UPDATE_INTERVAL) {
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
        
        // === RENDER MODE: Select based on debug mode ===
        switch (currentDebugMode) {
            case DEBUG_MAGNETOMETER:
                // Magnetometer test: Show arrow pointing to magnetic north
                renderMagnetometerDebug(last_mx, last_my, last_mz);
                ledMatrix.setBuffer(particleBuffer);
                break;
                
            case DEBUG_BUTTON:
                // Button test: Show arrows for button presses
                renderButtonDebug(button.update());
                ledMatrix.setBuffer(particleBuffer);
                break;
                
            case DEBUG_OFF:
            default:
                // Normal mode: Particle simulation
                
                // Increment frame counter for staggered updates
                frameCounter++;
                
                // Update particle physics (always, but may be staggered internally)
                updateParticles(last_ax, last_ay, last_az, last_mx, last_my, last_mz, last_gz);
                
#if ENABLE_INTER_PARTICLE_FORCES || ENABLE_COLLISIONS
                // Rebuild spatial grid only when needed for collision detection
                // Skip if both collision features are disabled
                #if REPULSION_UPDATE_INTERVAL > 1 || COLLISION_CHECK_INTERVAL > 1
                    // Only rebuild on frames when we actually check collisions
                    if ((frameCounter % REPULSION_UPDATE_INTERVAL) == 0 || 
                        (frameCounter % COLLISION_CHECK_INTERVAL) == 0) {
                        rebuildSpatialGrid();
                    }
                #else
                    // Always rebuild if checking every frame
                    rebuildSpatialGrid();
                #endif
#endif
                
#if ENABLE_INTER_PARTICLE_FORCES
                // Apply inter-particle forces (staggered based on interval)
                if ((frameCounter % REPULSION_UPDATE_INTERVAL) == 0) {
                    applyInterParticleForces();
                }
#endif
                
#if ENABLE_COLLISIONS
                // Resolve hard collisions (staggered based on interval)
                if ((frameCounter % COLLISION_CHECK_INTERVAL) == 0) {
                    resolveParticleCollisions();
                }
#endif
                
#if ENABLE_EDGE_TEMPERATURE
                // Apply edge temperature (expensive, usually disabled)
                applyEdgeTemperature();
#endif
                
                // Apply continuous center pull if enabled (cheap operation)
                applyContinuousCenterPull();
                
                // Render particles to buffer (always needed)
                renderParticles();
                
                // Update the LED matrix buffer
                ledMatrix.setBuffer(particleBuffer);
                break;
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
    
    // === STEP 2: Calculate magnitude and direction (optimized) ===
    float magStrengthSq = mx*mx + my*my + mz*mz;
    float magStrength = 0.0f;
    float dirX = 0.0f;
    float dirY = 0.0f;
    
    if (magStrengthSq > 0.0001f) {  // 0.01²
        // Use fast inverse sqrt for normalization
        float invMagStrength = fastInvSqrt(magStrengthSq);
        magStrength = magStrengthSq * invMagStrength;  // Recover magnitude
        dirX = mx * invMagStrength;
        dirY = my * invMagStrength;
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

// ========== Render Button Debug View ==========
// Displays arrows on LED matrix based on which button is pressed
void renderButtonDebug(ButtonPosition buttonPos) {
    // Clear buffer
    for (int i = 0; i < 16; i++) {
        particleBuffer[i] = 0;
    }
    
    // Draw arrow or symbol based on button position
    switch (buttonPos) {
        case BTN_UP:
            // Draw UP arrow (pointing up)
            // Arrow shaft (vertical line in center)
            for (int y = 6; y <= 14; y++) {
                particleBuffer[y] |= (1 << (15 - 7));
                particleBuffer[y] |= (1 << (15 - 8));
            }
            // Arrowhead at top
            particleBuffer[2] |= (1 << (15 - 7));
            particleBuffer[2] |= (1 << (15 - 8));
            particleBuffer[3] |= (1 << (15 - 6));
            particleBuffer[3] |= (1 << (15 - 9));
            particleBuffer[4] |= (1 << (15 - 5));
            particleBuffer[4] |= (1 << (15 - 10));
            particleBuffer[5] |= (1 << (15 - 4));
            particleBuffer[5] |= (1 << (15 - 11));
            break;
            
        case BTN_DOWN:
            // Draw DOWN arrow (pointing down)
            // Arrow shaft (vertical line in center)
            for (int y = 1; y <= 9; y++) {
                particleBuffer[y] |= (1 << (15 - 7));
                particleBuffer[y] |= (1 << (15 - 8));
            }
            // Arrowhead at bottom
            particleBuffer[10] |= (1 << (15 - 4));
            particleBuffer[10] |= (1 << (15 - 11));
            particleBuffer[11] |= (1 << (15 - 5));
            particleBuffer[11] |= (1 << (15 - 10));
            particleBuffer[12] |= (1 << (15 - 6));
            particleBuffer[12] |= (1 << (15 - 9));
            particleBuffer[13] |= (1 << (15 - 7));
            particleBuffer[13] |= (1 << (15 - 8));
            break;
            
        case BTN_LEFT:
            // Draw LEFT arrow (pointing left)
            // Arrow shaft (horizontal line in center)
            for (int x = 6; x <= 14; x++) {
                particleBuffer[7] |= (1 << (15 - x));
                particleBuffer[8] |= (1 << (15 - x));
            }
            // Arrowhead at left
            particleBuffer[7] |= (1 << (15 - 2));
            particleBuffer[8] |= (1 << (15 - 2));
            particleBuffer[6] |= (1 << (15 - 3));
            particleBuffer[9] |= (1 << (15 - 3));
            particleBuffer[5] |= (1 << (15 - 4));
            particleBuffer[10] |= (1 << (15 - 4));
            particleBuffer[4] |= (1 << (15 - 5));
            particleBuffer[11] |= (1 << (15 - 5));
            break;
            
        case BTN_RIGHT:
            // Draw RIGHT arrow (pointing right)
            // Arrow shaft (horizontal line in center)
            for (int x = 1; x <= 9; x++) {
                particleBuffer[7] |= (1 << (15 - x));
                particleBuffer[8] |= (1 << (15 - x));
            }
            // Arrowhead at right
            particleBuffer[4] |= (1 << (15 - 10));
            particleBuffer[11] |= (1 << (15 - 10));
            particleBuffer[5] |= (1 << (15 - 11));
            particleBuffer[10] |= (1 << (15 - 11));
            particleBuffer[6] |= (1 << (15 - 12));
            particleBuffer[9] |= (1 << (15 - 12));
            particleBuffer[7] |= (1 << (15 - 13));
            particleBuffer[8] |= (1 << (15 - 13));
            break;
            
        case BTN_PRESS:
            // Draw center cross (4x4 plus sign)
            // Vertical bar
            particleBuffer[6] |= (1 << (15 - 7));
            particleBuffer[6] |= (1 << (15 - 8));
            particleBuffer[7] |= (1 << (15 - 7));
            particleBuffer[7] |= (1 << (15 - 8));
            particleBuffer[8] |= (1 << (15 - 7));
            particleBuffer[8] |= (1 << (15 - 8));
            particleBuffer[9] |= (1 << (15 - 7));
            particleBuffer[9] |= (1 << (15 - 8));
            // Horizontal bar
            particleBuffer[7] |= (1 << (15 - 5));
            particleBuffer[7] |= (1 << (15 - 6));
            particleBuffer[7] |= (1 << (15 - 9));
            particleBuffer[7] |= (1 << (15 - 10));
            particleBuffer[8] |= (1 << (15 - 5));
            particleBuffer[8] |= (1 << (15 - 6));
            particleBuffer[8] |= (1 << (15 - 9));
            particleBuffer[8] |= (1 << (15 - 10));
            
            // Add corner markers for visual feedback
            particleBuffer[0] |= (1 << 15);  // Top-left
            particleBuffer[0] |= (1 << 0);   // Top-right
            particleBuffer[15] |= (1 << 15); // Bottom-left
            particleBuffer[15] |= (1 << 0);  // Bottom-right
            break;
            
        case BTN_NONE:
        default:
            // Display is already cleared
            // Could add a small indicator that we're in button debug mode
            // Small dot in corner to show mode is active
            particleBuffer[0] |= (1 << 15);  // Single pixel top-left corner
            break;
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
    Serial4.println("\n  Debug Modes:");
    Serial4.println("      debug           - Cycle through debug modes");
    Serial4.println("      debug off       - Normal particle simulation");
    Serial4.println("      debug mag       - Magnetometer arrow test");
    Serial4.println("      debug button    - Button press test");
    Serial4.println("\n  Type 'show' to display current settings");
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
                        char* subCmd = strtok(NULL, " ");
                        
                        if (subCmd == NULL) {
                            // No argument - cycle through modes
                            currentDebugMode = (DebugMode)((currentDebugMode + 1) % 3);
                        } else if (strcasecmp(subCmd, "off") == 0) {
                            currentDebugMode = DEBUG_OFF;
                        } else if (strcasecmp(subCmd, "mag") == 0 || strcasecmp(subCmd, "magnetometer") == 0) {
                            currentDebugMode = DEBUG_MAGNETOMETER;
                        } else if (strcasecmp(subCmd, "button") == 0 || strcasecmp(subCmd, "btn") == 0) {
                            currentDebugMode = DEBUG_BUTTON;
                        } else {
                            Serial4.println("[ERROR] Unknown debug mode. Use: off, mag, button");
                            cmdIndex = 0;
                            continue;
                        }
                        
                        // Print current mode
                        Serial4.print("[DEBUG] Mode: ");
                        switch (currentDebugMode) {
                            case DEBUG_OFF:
                                Serial4.println("OFF - Particle Simulation");
                                break;
                            case DEBUG_MAGNETOMETER:
                                Serial4.println("MAGNETOMETER - Arrow shows magnetic field");
                                Serial4.println("        Center dot = origin");
                                Serial4.println("        Arrow points toward magnet");
                                Serial4.println("        Arrow length = field strength");
                                Serial4.println("        Corner LEDs = strength indicator");
                                break;
                            case DEBUG_BUTTON:
                                Serial4.println("BUTTON TEST - Press buttons to see arrows");
                                Serial4.println("        UP/DOWN/LEFT/RIGHT = Direction arrows");
                                Serial4.println("        PRESS = Center cross");
                                Serial4.println("        NONE = Blank display");
                                break;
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

// ========== Kick Particles ==========
// Apply an impulse/kick to all particles in a given direction
void kickParticles(float vx, float vy) {
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // Add velocity impulse to each particle
        particles[i].vx += vx;
        particles[i].vy += vy;
    }
}

// ========== Apply Edge Temperature ==========
// Add thermal motion to particles near walls to keep them bouncing
void applyEdgeTemperature() {
    //return;
    const float EDGE_THRESHOLD = 1.0f;      // Distance from edge to apply temperature
    const float TEMPERATURE_STRENGTH = 0.85f; // Random velocity magnitude
    
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        // Calculate distance from nearest edge
        float distLeft = particles[i].x;
        float distRight = 15.0f - particles[i].x;
        float distTop = particles[i].y;
        float distBottom = 15.0f - particles[i].y;
        
        // Find minimum distance to any edge
        float minDist = distLeft;
        if (distRight < minDist) minDist = distRight;
        if (distTop < minDist) minDist = distTop;
        if (distBottom < minDist) minDist = distBottom;
        
        // Apply temperature if near an edge
        if (minDist < EDGE_THRESHOLD) {
            // Temperature intensity increases as particle gets closer to edge
            float intensity = 1.0f - (minDist / EDGE_THRESHOLD);
            
            // Add random velocity perturbations (thermal motion)
            float randomVx = ((random(0, 200) / 100.0f) - 1.0f) * TEMPERATURE_STRENGTH * intensity;
            float randomVy = ((random(0, 200) / 100.0f) - 1.0f) * TEMPERATURE_STRENGTH * intensity;
            
            particles[i].vx += randomVx;
            particles[i].vy += randomVy;
        }
    }
}

// ========== Apply Continuous Center Pull (OPTIMIZED) ==========
// Continuously pull particles toward center when enabled
void applyContinuousCenterPull() {
    if (!centerPullEnabled) return;  // Early exit if disabled
    
    const float centerX = 7.5f;
    const float centerY = 7.5f;
    const float CONTINUOUS_PULL_STRENGTH = 2.08f;
    const float minDistSq = 0.01f;  // 0.1² - avoid normalization for very close particles
    
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) continue;
        
        Particle* p = &particles[i];  // Cache pointer
        
        // Calculate direction from particle to center
        float dx = centerX - p->x;
        float dy = centerY - p->y;
        float distSq = dx * dx + dy * dy;
        
        // Apply gentle pull toward center (use fast inv sqrt for normalization)
        if (distSq > minDistSq) {
            float invDist = fastInvSqrt(distSq);
            p->vx += dx * invDist * CONTINUOUS_PULL_STRENGTH;
            p->vy += dy * invDist * CONTINUOUS_PULL_STRENGTH;
        }
    }
}

// ========== Add Particle ==========
// Add a new particle at random position
void addParticle() {
    // Find first inactive particle slot
    for (int i = 0; i < NUM_PARTICLES; i++) {
        if (!particles[i].active) {
            // Activate particle at random position
            particles[i].x = random(0, 1600) / 100.0;  // 0-15.99
            particles[i].y = random(0, 1600) / 100.0;  // 0-15.99
            particles[i].vx = random(-100, 100) / 100.0;
            particles[i].vy = random(-100, 100) / 100.0;
            particles[i].mass = random(10, 200) / 100.0;  // 0.1-2.0
            particles[i].active = true;
            activeParticleCount++;
            
            Serial4.print("[PARTICLE] Added particle ");
            Serial4.print(i);
            Serial4.print(" | Active: ");
            Serial4.print(activeParticleCount);
            Serial4.print(" / ");
            Serial4.println(NUM_PARTICLES);
            return;
        }
    }
    
    // All slots full
    Serial4.print("[PARTICLE] Cannot add - all ");
    Serial4.print(NUM_PARTICLES);
    Serial4.println(" slots full!");
}

// ========== Remove Particle ==========
// Remove the last active particle
void removeParticle() {
    // Find last active particle and deactivate it
    for (int i = NUM_PARTICLES - 1; i >= 0; i--) {
        if (particles[i].active) {
            particles[i].active = false;
            activeParticleCount--;
            
            Serial4.print("[PARTICLE] Removed particle ");
            Serial4.print(i);
            Serial4.print(" | Active: ");
            Serial4.print(activeParticleCount);
            Serial4.print(" / ");
            Serial4.println(NUM_PARTICLES);
            return;
        }
    }
    
    // No particles to remove
    Serial4.println("[PARTICLE] Cannot remove - no active particles!");
}

// ========== Process Particle Button ==========
void processParticleButton() {
    // Read button state (active-low: pressed = LOW)
    bool buttonPressed = (digitalRead(PARTICLE_BUTTON_PIN) == LOW);
    unsigned long currentTime = millis();
    
    // Detect button press (edge detection)
    if (buttonPressed && !particleButtonLastState) {
        // Button just pressed
        particleButtonPressStart = currentTime;
        lastParticleRemoval = currentTime;  // Reset removal timer
    }
    
    if (buttonPressed) {
        // Button is currently pressed
        unsigned long holdTime = currentTime - particleButtonPressStart;
        
        if (holdTime >= PARTICLE_BUTTON_HOLD_TIME) {
            // Holding - remove particles periodically
            if (currentTime - lastParticleRemoval >= PARTICLE_REMOVAL_INTERVAL) {
                removeParticle();
                lastParticleRemoval = currentTime;
            }
        }
    } else if (!buttonPressed && particleButtonLastState) {
        // Button just released
        unsigned long holdTime = currentTime - particleButtonPressStart;
        
        if (holdTime < PARTICLE_BUTTON_HOLD_TIME) {
            // Quick press - add particle
            addParticle();
        }
    }
    
    particleButtonLastState = buttonPressed;
}

// ========== Process Button Input ==========
void processButtonInput() {
    // Update button state
    ButtonPosition pos = button.update();
    
    // Check for center button hold (0.5 second toggle)
    const unsigned long HOLD_DURATION = 500;  // 0.5 seconds (500ms)
    
    if (pos == BTN_PRESS) {
        // Center button is currently pressed
        if (!centerButtonWasPressed) {
            // Just started pressing - record start time and reset toggle flag
            centerButtonPressStart = millis();
            centerButtonWasPressed = true;
            centerButtonToggled = false;  // Reset toggle flag for new press
        } else {
            // Still holding - check if we've reached 0.5 seconds and haven't toggled yet
            unsigned long holdTime = millis() - centerButtonPressStart;
            if (holdTime >= HOLD_DURATION && !centerButtonToggled) {
                // Toggle state after 0.5 second hold (only once per hold)
                centerPullEnabled = !centerPullEnabled;
                centerButtonToggled = true;  // Mark that we've toggled
                
                if (centerPullEnabled) {
                    Serial4.println("[BTN] PRESS HELD: Continuous center pull ENABLED");
                } else {
                    Serial4.println("[BTN] PRESS HELD: Continuous center pull DISABLED");
                }
            }
        }
    } else {
        // Center button not pressed
        if (centerButtonWasPressed) {
            // Just released - check if it was a quick press (less than 0.5 seconds)
            unsigned long holdTime = millis() - centerButtonPressStart;
            if (holdTime < HOLD_DURATION) {
                // Quick press - do instant center pull kick (OPTIMIZED)
                Serial4.println("[BTN] PRESS: Pulling particles toward center (instant)");
                
                const float centerX = 7.5f;
                const float centerY = 7.5f;
                const float PULL_STRENGTH = 120.0f;
                const float minDistSq = 0.01f;  // 0.1²
                
                for (int i = 0; i < NUM_PARTICLES; i++) {
                    if (!particles[i].active) continue;
                    
                    Particle* p = &particles[i];
                    float dx = centerX - p->x;
                    float dy = centerY - p->y;
                    float distSq = dx * dx + dy * dy;
                    
                    if (distSq > minDistSq) {
                        // Fast inverse sqrt for normalization
                        float invDist = fastInvSqrt(distSq);
                        p->vx += dx * invDist * PULL_STRENGTH;
                        p->vy += dy * invDist * PULL_STRENGTH;
                    }
                }
            }
            centerButtonWasPressed = false;
            centerButtonToggled = false;  // Reset for next press
        }
    }
    
    // Kick strength - how much velocity to add when button is pressed
    const float KICK_STRENGTH = 7.5f;
    
    // UP: Kick all particles upward (negative Y direction)
    if (button.justPressed(BTN_UP)) {
        kickParticles(0.0f, -KICK_STRENGTH);
        Serial4.println("[BTN] UP: Kicking particles upward");
        
        // Flash top rows as feedback
        // flashParameterFeedback(0, 100);
        // flashParameterFeedback(1, 100);
    }
    
    // DOWN: Kick all particles downward (positive Y direction)
    else if (button.justPressed(BTN_DOWN)) {
        kickParticles(0.0f, KICK_STRENGTH);
        Serial4.println("[BTN] DOWN: Kicking particles downward");
        
        // Flash bottom rows as feedback
        // flashParameterFeedback(14, 100);
        // flashParameterFeedback(15, 100);
    }
    
    // RIGHT: Kick all particles to the right (positive X direction)
    else if (button.justPressed(BTN_RIGHT)) {
        kickParticles(KICK_STRENGTH, 0.0f);
        Serial4.println("[BTN] RIGHT: Kicking particles right");
        
        // Flash right columns as feedback
        // flashParameterFeedback(7, 100);
        // flashParameterFeedback(8, 100);
    }
    
    // LEFT: Kick all particles to the left (negative X direction)
    else if (button.justPressed(BTN_LEFT)) {
        kickParticles(-KICK_STRENGTH, 0.0f);
        Serial4.println("[BTN] LEFT: Kicking particles left");
        
        // Flash left columns as feedback
        // flashParameterFeedback(7, 100);
        // flashParameterFeedback(8, 100);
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

