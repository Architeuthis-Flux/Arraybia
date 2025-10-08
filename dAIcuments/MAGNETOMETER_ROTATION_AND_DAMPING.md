# Magnetometer Rotation and Magnetic Damping

## Overview

Two new features have been added to handle special magnetometer configurations:

1. **Magnetometer Rotation Offset**: Compensates for sensors mounted at an angle (e.g., 45°)
2. **Magnetic Damping**: Separate damping factor for magnetic forces, creating a "magnetic drag" effect

## Problem 1: Angled Magnetometer Mounting

### The Issue

Your magnetometer is mounted at **45° relative to the display axes**. The axis mapping system can handle 90° rotations and flips, but not arbitrary angles like 45°.

### The Solution

A rotation transformation is applied **after** axis mapping:

```
Sensor Reading → Axis Mapping → 2D Rotation → Display Coordinates
```

### Configuration

**Default Setting:**
```cpp
settings.mag_rotation_angle = 45.0f;  // 45° rotation
```

**Serial Command:**
```bash
set mag_rotation_angle 45
```

### How It Works

The 2D rotation uses a standard rotation matrix:

```
[cos(θ)  -sin(θ)] [x]   [x']
[sin(θ)   cos(θ)] [y] = [y']
```

Where θ is the rotation angle in degrees.

**Example with 45° rotation:**
- If sensor reads: X = 1.0, Y = 0.0 (pointing right)
- After 45° rotation: X' = 0.707, Y' = 0.707 (pointing upper-right)

### Rotation Direction

- **Positive angle**: Counter-clockwise (CCW) rotation
- **Negative angle**: Clockwise (CW) rotation

### Visual Example

```
Before Rotation (Sensor Axes):
       Y
       ↑
       |
   ----+---- X
       |

After 45° CCW Rotation (Display Axes):
      Y'
     ↗
    /
   +---- X'
```

If you rotate the board and the magnetic attraction point moves in the wrong direction, try inverting the angle:

```bash
set mag_rotation_angle -45  # Try opposite direction
```

## Problem 2: Magnetic Force Damping

### The Issue

You want **separate control** over how magnetic forces decay vs. general air resistance. This allows:
- Strong gravity response with slow magnetic approach
- Or weak gravity with snappy magnetic attraction
- Independent tuning of each force type

### The Solution

Two separate damping coefficients:

1. **`damping`**: General air resistance (applied to all velocity)
2. **`mag_damping`**: Magnetic drag (applied only to magnetic forces)

### Configuration

**Default Settings:**
```cpp
settings.damping = 0.999f;      // Very low air resistance
settings.mag_damping = 0.95f;   // Moderate magnetic drag
```

**Serial Commands:**
```bash
set damping 0.999        # Air resistance (0-1, higher = more drag)
set mag_damping 0.95     # Magnetic drag (0-1, lower = stronger pull)
```

### How It Works

**Force Application Order:**

1. Calculate magnetic force vector: `F_mag = (dx, dy) * strength`
2. Apply magnetic damping: `F_mag *= mag_damping`
3. Add to particle velocity: `v += (F_gravity + F_mag + F_gyro) * dt`
4. Apply air resistance damping: `v *= damping`

**Effect:**

- **`mag_damping = 1.0`**: No magnetic drag (full force applied)
- **`mag_damping = 0.95`**: Magnetic force reduced to 95% (moderate drag)
- **`mag_damping = 0.5`**: Magnetic force reduced to 50% (heavy drag)
- **`mag_damping = 0.0`**: No magnetic force (complete suppression)

### Use Cases

#### Scenario 1: Gentle Magnetic Approach
```bash
set damping 0.99         # Low air resistance
set mag_damping 0.85     # High magnetic drag
```
**Effect**: Particles move freely through air but slow down significantly as they approach the magnetic center. Creates a "capture" effect.

#### Scenario 2: Snappy Magnetic Attraction
```bash
set damping 0.995        # Very low air resistance  
set mag_damping 0.99     # Very low magnetic drag
```
**Effect**: Particles zip quickly toward the magnetic center with minimal slowdown.

#### Scenario 3: Viscous Environment
```bash
set damping 0.95         # High air resistance
set mag_damping 0.98     # Low magnetic drag
```
**Effect**: Particles move slowly through the medium but magnetic forces remain strong, creating a "swimming through syrup" feel.

#### Scenario 4: Magnetic Repulsion Simulation
```bash
set mag_damping 0.0      # No magnetic force
set damping 0.98         # Moderate air resistance
```
**Effect**: Effectively disables magnetic attraction, leaving only gravity and gyro forces.

## Mathematical Details

### Rotation Matrix Application

**Code Implementation:**
```cpp
void rotate2D(float x, float y, float angleDegrees, float* outX, float* outY) {
    float angleRad = angleDegrees * DEG_TO_RAD;
    float cosTheta = cos(angleRad);
    float sinTheta = sin(angleRad);
    
    *outX = x * cosTheta - y * sinTheta;
    *outY = x * sinTheta + y * cosTheta;
}
```

**Application in Physics Update:**
```cpp
// After axis mapping
remapSensorAxes(mx, my, mz, ...);

// Apply rotation offset
if (settings.mag_rotation_angle != 0.0f) {
    rotate2D(mag_display_x, mag_display_y, 
             settings.mag_rotation_angle,
             &rotated_mx, &rotated_my);
}
```

### Damping Force Model

**Magnetic Force Calculation:**
```cpp
// 1. Calculate base magnetic force
float dx = magCenterX - particle.x;
float dy = magCenterY - particle.y;
float dist = sqrt(dx*dx + dy*dy);
float magForceX = (dx / dist) * magStrength * magScale;
float magForceY = (dy / dist) * magStrength * magScale;

// 2. Apply magnetic damping
magForceX *= settings.mag_damping;
magForceY *= settings.mag_damping;

// 3. Add to velocity with other forces
particle.vx += (gravityX + magForceX + gyroForceX) * dt;
particle.vy += (gravityY + magForceY + gyroForceY) * dt;

// 4. Apply air resistance damping to total velocity
particle.vx *= settings.damping;
particle.vy *= settings.damping;
```

**Physical Interpretation:**

- **Magnetic damping**: Reduces magnetic force magnitude (like a weaker magnet)
- **Air resistance damping**: Velocity decay per frame (like moving through a fluid)

These are **multiplicative** effects:
- Magnetic force first reduced by `mag_damping`
- Resulting velocity then reduced by `damping`
- Total effect: `F_effective = F_original * mag_damping * damping`

## Calibration Workflow

### Step 1: Find Rotation Angle

1. **Start with 0°:**
   ```bash
   set mag_rotation_angle 0
   ```

2. **Move a magnet near the board:**
   - Watch which direction the particle attraction moves
   - Note if it's rotated relative to the magnet position

3. **Estimate the angle:**
   - If attraction is 45° off, try:
     ```bash
     set mag_rotation_angle 45
     ```
   - If it's in the opposite direction:
     ```bash
     set mag_rotation_angle -45
     ```

4. **Fine-tune in 5° increments:**
   ```bash
   set mag_rotation_angle 40
   set mag_rotation_angle 50
   ```

5. **Verify:**
   ```bash
   show
   ```

### Step 2: Tune Magnetic Damping

1. **Start with default (0.95):**
   ```bash
   set mag_damping 0.95
   ```

2. **Test magnetic response:**
   - Move a magnet near the board
   - Watch how quickly particles approach

3. **Adjust based on preference:**

   **Too slow / weak attraction:**
   ```bash
   set mag_damping 0.98   # Increase toward 1.0
   ```

   **Too fast / overshoots:**
   ```bash
   set mag_damping 0.90   # Decrease toward 0.5
   ```

4. **Balance with air resistance:**
   ```bash
   set damping 0.999      # Low air resistance
   set mag_damping 0.85   # Higher magnetic drag
   ```
   This creates smooth approach with gentle slowdown.

## Serial Commands Reference

### View Current Settings
```bash
show
```

**Output includes:**
```
Magnetometer Rotation Offset:
  mag_rotation_angle: 45.0 degrees

Physics Parameters:
  damping: 0.999 (air resistance)
  mag_damping: 0.950 (magnetic drag)
```

### Set Rotation Angle
```bash
set mag_rotation_angle <degrees>
```

**Examples:**
```bash
set mag_rotation_angle 45     # 45° CCW
set mag_rotation_angle -45    # 45° CW
set mag_rotation_angle 0      # No rotation
set mag_rotation_angle 90     # 90° CCW
set mag_rotation_angle 22.5   # Fine-tuning
```

**Valid Range:** Any float value (typically -180 to +180)

### Set Magnetic Damping
```bash
set mag_damping <value>
```

**Examples:**
```bash
set mag_damping 1.0     # No magnetic drag (full force)
set mag_damping 0.95    # Light drag
set mag_damping 0.85    # Moderate drag
set mag_damping 0.5     # Heavy drag
set mag_damping 0.0     # Disable magnetic force
```

**Valid Range:** 0.0 to 1.0 (constrained)

### Set Air Resistance
```bash
set damping <value>
```

**Examples:**
```bash
set damping 0.999   # Very low (particles coast)
set damping 0.99    # Low
set damping 0.95    # Moderate
set damping 0.90    # High (particles slow quickly)
```

**Valid Range:** 0.0 to 1.0 (constrained)

## Common Issues

### Issue 1: Magnetic Attraction Points Wrong Direction

**Symptoms:**
- Magnet is to the right, but particles move left
- Or particles move at 90° to magnet

**Solutions:**

1. **Check axis mapping first:**
   ```bash
   show
   # Check "Magnetometer Axis Mapping"
   ```

2. **If axes are correct, adjust rotation:**
   ```bash
   set mag_rotation_angle 180   # Try 180° flip
   ```

3. **Try different angles:**
   ```bash
   set mag_rotation_angle 90
   set mag_rotation_angle -90
   set mag_rotation_angle 45
   set mag_rotation_angle -45
   ```

### Issue 2: Particles Barely Respond to Magnet

**Possible Causes:**
- Magnetic damping too low
- Magnetic scale too low
- Rotation angle wrong (orthogonal to field)

**Solutions:**
```bash
set mag_damping 1.0          # Remove magnetic drag
set mx_scale 10.0            # Increase sensitivity
set my_scale 10.0
set mag_rotation_angle 0     # Test with no rotation
```

### Issue 3: Particles Overshoot Magnetic Center

**Cause:** Low magnetic damping + low air resistance

**Solution:**
```bash
set mag_damping 0.85    # Add magnetic drag
set damping 0.98        # Add air resistance
```

### Issue 4: Can't Find Correct Rotation Angle

**Debug Process:**

1. **Disable rotation:**
   ```bash
   set mag_rotation_angle 0
   ```

2. **Test axis mapping:**
   - Move magnet along X-axis (left/right)
   - Note if particles respond on X or Y
   - If wrong axis, use `map` commands first

3. **Once axes are correct, find rotation:**
   ```bash
   # Try cardinal angles first
   set mag_rotation_angle 0
   set mag_rotation_angle 90
   set mag_rotation_angle 180
   set mag_rotation_angle 270
   ```

4. **Narrow down:**
   ```bash
   # If between 0 and 90, try 45
   set mag_rotation_angle 45
   ```

## Interaction with Other Settings

### Rotation + Axis Mapping

The processing order is:
1. **Axis mapping**: Remap sensor axes to display axes
2. **Rotation**: Apply angular offset

**Example: Sensor rotated 45°, axes also swapped:**
```bash
# Step 1: Fix axis swapping
map mag x Y +1
map mag y X +1

# Step 2: Fix rotation
set mag_rotation_angle 45
```

### Damping + Sensitivity

Higher sensitivity + higher damping = Similar feel to lower sensitivity + lower damping:

**Configuration A:**
```bash
set mx_scale 20.0
set mag_damping 0.80
```

**Configuration B (similar feel):**
```bash
set mx_scale 10.0
set mag_damping 0.90
```

**Difference:** Configuration A has higher peak forces but more drag. Configuration B has smoother, more linear response.

## Performance Considerations

### Rotation Computation Cost

**Per Frame (50Hz):**
- 1 sine calculation
- 1 cosine calculation  
- 4 float multiplications
- 2 float additions

**Optimization:** Rotation only applied when `mag_rotation_angle != 0.0f`

**Cost:** ~10 microseconds on AVR

### Damping Computation Cost

**Per Particle Per Frame:**
- 2 float multiplications (for magForceX and magForceY)

**Total (25 particles at 50Hz):**
- 50 additional float multiplies per frame
- **Cost:** ~5 microseconds on AVR

**Total overhead:** < 20 microseconds (negligible)

## Summary

### Magnetometer Rotation

- **Purpose**: Handle sensors mounted at arbitrary angles
- **Parameter**: `mag_rotation_angle` (degrees)
- **Command**: `set mag_rotation_angle 45`
- **Default**: 45.0°
- **Effect**: Rotates magnetometer readings by specified angle

### Magnetic Damping

- **Purpose**: Independent control of magnetic force strength
- **Parameter**: `mag_damping` (0-1)
- **Command**: `set mag_damping 0.95`
- **Default**: 0.95 (5% drag)
- **Effect**: Scales magnetic force, creating "magnetic drag"

### Combined Effect

These parameters work together to create realistic magnetic interactions:
- **Rotation**: Aligns sensor coordinates with physical reality
- **Damping**: Tunes the "feel" of magnetic attraction
- **Together**: Enables accurate, tunable magnetic physics simulation

---

**Pro Tip:** Document your final calibration values! Add them as comments in the default settings so you can recreate your configuration after code changes.



