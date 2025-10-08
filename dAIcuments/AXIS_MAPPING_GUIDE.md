# Axis Mapping Configuration Guide

## Overview

The axis mapping system allows you to configure how the physical sensor axes map to the logical display axes. This is essential when:

- Your sensor is mounted in a different orientation than expected
- The sensor's X/Y/Z axes don't align with your display's coordinate system
- You need to invert axes due to mounting orientation
- You want to experiment with different control schemes

## Problem Statement

**Common Scenario:**
Your accelerometer reads that tilting the board "forward" increases sensor Y, but you want that motion to affect display X instead. Without axis mapping, you'd need to rewire hardware or modify sensor driver code.

**Solution:**
Configure the axis mapping to transform sensor coordinates → display coordinates at runtime via serial commands.

## Coordinate Systems

### Sensor Coordinate System (Physical)
This is defined by how the sensor chip is mounted on your PCB:
- **Sensor X**: Physical X axis of the sensor IC
- **Sensor Y**: Physical Y axis of the sensor IC  
- **Sensor Z**: Physical Z axis of the sensor IC

### Display Coordinate System (Logical)
This is what you want the physics simulation to respond to:
- **Display X**: Left/right motion on the LED matrix (columns 0-15)
- **Display Y**: Up/down motion on the LED matrix (rows 0-15)
- **Display Z**: Depth effect (subtle influence on motion)

## Configuration Structure

Each display axis can be mapped to any sensor axis with optional sign inversion:

```cpp
struct AxisMapping {
    AxisID source;   // Which sensor axis to use (AXIS_X, AXIS_Y, AXIS_Z)
    int8_t sign;     // +1 (normal) or -1 (inverted)
};
```

### Default Configuration (Identity Mapping)

```cpp
// Display X = +Sensor X
settings.accel_map_x = {AXIS_X, +1};

// Display Y = +Sensor Y
settings.accel_map_y = {AXIS_Y, +1};

// Display Z = +Sensor Z
settings.accel_map_z = {AXIS_Z, +1};
```

This assumes the sensor is mounted "correctly" aligned with the display.

## Serial Commands

### 1. Map Command

**Syntax:**
```
map <sensor> <display> <source> <sign>
```

**Parameters:**
- `<sensor>`: `accel` or `mag` (accelerometer or magnetometer)
- `<display>`: `x`, `y`, or `z` (which display axis to configure)
- `<source>`: `X`, `Y`, or `Z` (which sensor axis to read from)
- `<sign>`: `+1` or `-1` (direction: normal or inverted)

**Examples:**

```bash
# Display X should read from sensor Y axis, inverted
map accel x Y -1

# Display Y should read from sensor X axis, normal
map accel y X +1

# Display Z stays at sensor Z, normal
map accel z Z +1

# Same mappings for magnetometer
map mag x Y -1
map mag y X +1
map mag z Z +1
```

**Result:**
```
[OK] accel display x = -sensor Y
[OK] accel display y = +sensor X
```

### 2. Preset Command

Quick configurations for common scenarios.

**Syntax:**
```
preset <name>
```

**Available Presets:**

#### `preset identity`
Resets to default 1:1 mapping (X→X, Y→Y, Z→Z)
```
Display X = +Sensor X
Display Y = +Sensor Y
Display Z = +Sensor Z
```

#### `preset swap_xy`
Swaps X and Y axes (useful if display is rotated 90°)
```
Display X = +Sensor Y
Display Y = +Sensor X
Display Z = +Sensor Z
```

#### `preset flip_x`
Inverts X axis (mirrors left/right)
```
Display X = -Sensor X
Display Y = +Sensor Y
Display Z = +Sensor Z
```

#### `preset flip_y`
Inverts Y axis (mirrors up/down)
```
Display X = +Sensor X
Display Y = -Sensor Y
Display Z = +Sensor Z
```

**Examples:**
```bash
preset identity      # Reset to defaults
preset swap_xy       # Rotate 90°
preset flip_x        # Mirror horizontally
preset flip_y        # Mirror vertically
```

### 3. Show Command

Display current axis mapping configuration:

```bash
show
```

**Output:**
```
========== CURRENT SETTINGS ==========

Accelerometer Axis Mapping (Sensor → Display):
  Display X: +Y
  Display Y: -X
  Display Z: +Z

Magnetometer Axis Mapping (Sensor → Display):
  Display X: +Y
  Display Y: -X
  Display Z: +Z
```

## Practical Calibration Workflow

### Step 1: Identify the Problem

Run `show` and tilt your board in different directions while watching the particle motion:

```bash
show
```

Observe:
- **Tilt board left**: Do particles move left? (Expected: yes)
- **Tilt board right**: Do particles move right? (Expected: yes)
- **Tilt board forward**: Do particles move up? (Expected: yes)
- **Tilt board back**: Do particles move down? (Expected: yes)

### Step 2: Diagnose Axis Issues

Common problems and their symptoms:

| Symptom | Problem | Solution |
|---------|---------|----------|
| Tilt left → particles go up | X and Y swapped | `preset swap_xy` |
| Tilt left → particles go right | X axis inverted | `preset flip_x` |
| Tilt forward → particles go down | Y axis inverted | `preset flip_y` |
| Tilt left → particles go down | Both X and Y wrong | Custom mapping needed |

### Step 3: Apply Quick Fix

Try presets first:

```bash
# Try swapping X and Y
preset swap_xy

# Test by tilting board
# If left/right is now wrong, flip X
preset flip_x

# If up/down is now wrong, flip Y
preset flip_y
```

### Step 4: Fine-Tune with Map Commands

If presets don't work, use manual mapping:

**Example: Sensor rotated 90° CCW, X axis inverted**

```bash
# Display X should come from sensor Y, but inverted
map accel x Y -1

# Display Y should come from sensor X, normal
map accel y X +1

# Z stays the same
map accel z Z +1

# Apply same to magnetometer
map mag x Y -1
map mag y X +1
map mag z Z +1
```

### Step 5: Verify

```bash
show
```

Check output and test motion again.

## Understanding Axis Transformations

### Mathematical Representation

For display axis D and sensor axes (Sx, Sy, Sz):

```
Display_X = sign_x * Sensor_source_x
Display_Y = sign_y * Sensor_source_y
Display_Z = sign_z * Sensor_source_z
```

### Example Transformations

#### Example 1: Sensor Rotated 90° Clockwise

Physical observation:
- Sensor X points where display Y should be
- Sensor Y points opposite of where display X should be
- Sensor Z is correct

Configuration:
```bash
map accel x Y -1    # Display X = -Sensor Y
map accel y X +1    # Display Y = +Sensor X
map accel z Z +1    # Display Z = +Sensor Z
```

#### Example 2: Sensor Upside Down

Physical observation:
- Sensor X is backwards from display X
- Sensor Y is backwards from display Y
- Sensor Z is backwards from display Z

Configuration:
```bash
preset identity     # Start fresh
preset flip_x       # Invert X
preset flip_y       # Invert Y
map accel z Z -1    # Invert Z manually
map mag z Z -1      # Same for magnetometer
```

#### Example 3: Sensor Rotated 180°

Configuration:
```bash
map accel x X -1    # Display X = -Sensor X
map accel y Y -1    # Display Y = -Sensor Y
map accel z Z +1    # Display Z = +Sensor Z
```

Or more simply:
```bash
preset flip_x
preset flip_y
```

## Implementation Details

### Code Flow

1. **Sensor Reading** (in `updatePhysicsAndRender()`)
   ```cpp
   accelerometer.readAcceleration(&accel_data);
   // Raw: ax = sensor_x, ay = sensor_y, az = sensor_z
   ```

2. **Axis Remapping** (in `updateParticles()`)
   ```cpp
   remapSensorAxes(ax, ay, az,
                   settings.accel_map_x,
                   settings.accel_map_y,
                   settings.accel_map_z,
                   &display_x, &display_y, &display_z);
   ```

3. **Physics Calculation**
   ```cpp
   // Now use display-coordinate values
   float gravityX = display_x * settings.accel_x_scale;
   float gravityY = display_y * settings.accel_y_scale;
   ```

### Remapping Function

```cpp
float applyAxisMapping(float sensorX, float sensorY, float sensorZ, 
                       const AxisMapping& mapping) {
    float value = 0.0f;
    
    // Select source axis
    switch (mapping.source) {
        case AXIS_X: value = sensorX; break;
        case AXIS_Y: value = sensorY; break;
        case AXIS_Z: value = sensorZ; break;
        default: value = 0.0f; break;
    }
    
    // Apply sign
    return value * mapping.sign;
}
```

### Separate Sensor Mappings

The accelerometer and magnetometer have **independent** axis mappings:

- `settings.accel_map_x/y/z` - For accelerometer (gravity)
- `settings.mag_map_x/y/z` - For magnetometer (attraction point)

This allows different orientations if sensors are mounted differently.

## Common Issues and Solutions

### Issue 1: Motion is Perpendicular to Tilt

**Cause:** X and Y axes are swapped

**Solution:**
```bash
preset swap_xy
```

### Issue 2: Motion is Opposite to Tilt (One Axis)

**Cause:** One axis is inverted

**Solution:**
```bash
preset flip_x    # If left/right is reversed
preset flip_y    # If up/down is reversed
```

### Issue 3: Diagonal Motion Issues

**Cause:** One axis correct, one axis wrong

**Solution:**
```bash
# Find which axis is wrong, then fix it
map accel x X -1    # Flip X if needed
# OR
map accel y Y -1    # Flip Y if needed
```

### Issue 4: No Motion at All

**Cause:** Axis mapped to AXIS_NONE or sensor not working

**Solution:**
```bash
preset identity     # Reset to defaults
show               # Verify mappings
```

### Issue 5: Erratic Motion

**Cause:** Sensitivity too high, not a mapping issue

**Solution:**
```bash
set ax_scale 0.15
set ay_scale 0.15
```

## Advanced: Creating Custom Presets

You can modify the code to add your own presets in `processSerialCommands()`:

```cpp
else if (strcasecmp(presetName, "my_custom") == 0) {
    // Your custom orientation
    settings.accel_map_x = {AXIS_Z, -1};  // Display X = -Sensor Z
    settings.accel_map_y = {AXIS_X, +1};  // Display Y = +Sensor X
    settings.accel_map_z = {AXIS_Y, +1};  // Display Z = +Sensor Y
    
    // Same for magnetometer
    settings.mag_map_x = {AXIS_Z, -1};
    settings.mag_map_y = {AXIS_X, +1};
    settings.mag_map_z = {AXIS_Y, +1};
    
    Serial4.println("[OK] Applied custom orientation");
}
```

Then use it:
```bash
preset my_custom
```

## Testing Strategy

### Systematic Testing

1. **Reset to known state:**
   ```bash
   preset identity
   ```

2. **Test each axis individually:**
   ```bash
   # Tilt LEFT only - particles should move LEFT
   # Tilt RIGHT only - particles should move RIGHT
   # Tilt FORWARD only - particles should move UP
   # Tilt BACK only - particles should move DOWN
   ```

3. **If any direction is wrong, note it:**
   - Wrong axis (left → up): Axes are swapped
   - Wrong direction (left → right): Axis is inverted

4. **Apply corrections and retest:**
   ```bash
   preset swap_xy    # If axes are swapped
   preset flip_x     # If left/right is backwards
   preset flip_y     # If up/down is backwards
   ```

5. **Test diagonal motion:**
   ```bash
   # Tilt diagonally - particles should move diagonally
   ```

## Performance Considerations

- **Zero Runtime Cost**: Axis mapping is computed once per physics frame (50Hz)
- **No Memory Overhead**: Mapping stored as small struct (2 bytes per axis)
- **Fast Execution**: Simple switch + multiply operation

## Compatibility

This axis mapping system works with:
- ✅ Accelerometer (MXC4005XC)
- ✅ Magnetometer (MMC5633NJL)
- ❌ Gyroscope (ISZ2510 is 1-axis only, Z rotation only)

Gyroscope has no remapping since it only provides Z-axis rotation.

## Summary

The axis mapping system provides a powerful, runtime-configurable way to correct sensor orientation mismatches without hardware changes or driver modifications.

**Key Benefits:**
1. **No code changes** - Configure via serial commands
2. **Reversible** - Easy to reset with `preset identity`
3. **Fast iteration** - Test different configurations in seconds
4. **Persistent** - Settings remain until power cycle
5. **Independent** - Accel and mag can have different mappings

**Recommended Workflow:**
1. Start with `preset identity`
2. Test motion in all directions
3. Apply presets (`swap_xy`, `flip_x`, `flip_y`) as needed
4. Fine-tune with `map` commands if required
5. Run `show` to document final configuration

---

**Pro Tip:** Once you've found the correct mapping, document it! Add it to your board's calibration notes or create a custom preset in code for future use.



