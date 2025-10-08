# Particle Physics System with Collision Detection and Tunable Sensitivity

## Overview

The particle simulation system has been completely refactored to prevent particles from congregating into a single point and to provide extensive tuning controls for all sensor axes and physics parameters.

## Key Improvements

### 1. **Inter-Particle Forces** ✨
Particles now repel each other when they get too close, preventing clustering at a single point:
- **Inverse-square repulsion force**: Force increases rapidly as particles approach
- **Configurable repulsion distance**: Control how far away particles start pushing each other
- **Adjustable repulsion strength**: Fine-tune the intensity of the repelling force

### 2. **Elastic Collision Physics** 🎱
Particles now bounce off each other with realistic physics:
- **Hard collision detection**: Particles detect when they physically overlap
- **Elastic bounce**: Momentum is exchanged between colliding particles
- **Separation algorithm**: Prevents particles from getting stuck inside each other
- **Coefficient of restitution**: 0.8 (particles lose 20% of energy per collision)

### 3. **Per-Axis Sensor Sensitivity** 🎚️
Complete control over how each sensor axis affects particle movement:

#### Accelerometer (3 axes)
- `accel_x_scale`: Horizontal gravity effect
- `accel_y_scale`: Vertical gravity effect  
- `accel_z_scale`: 3D tilt effect

#### Magnetometer (3 axes)
- `mag_x_scale`: X-axis magnetic field influence
- `mag_y_scale`: Y-axis magnetic field influence
- `mag_z_scale`: Z-axis magnetic field influence

#### Gyroscope (1 axis)
- `gyro_z_scale`: Rotational force creating swirl/vortex effects

### 4. **Tunable Physics Parameters** ⚙️
Fine-tune the particle behavior:
- `damping`: Air resistance (0-1, default: 0.92)
- `bounce`: Wall bounce coefficient (0-1, default: 0.6)
- `repulsion_strength`: Inter-particle repulsion force (default: 0.5)
- `repulsion_distance`: Distance at which repulsion starts (default: 2.0 pixels)
- `collision_radius`: Particle "size" for collision detection (default: 0.5 pixels)

## Default Settings

```cpp
// Accelerometer scales (gravity effect)
accel_x_scale = 0.15   // Moderate X response
accel_y_scale = 0.15   // Moderate Y response
accel_z_scale = 0.05   // Light Z response (less visible on 2D)

// Magnetometer scales (attraction effect)
mag_x_scale = 0.08     // Light X attraction
mag_y_scale = 0.08     // Light Y attraction
mag_z_scale = 0.03     // Very light Z attraction

// Gyroscope scale (rotation effect)
gyro_z_scale = 0.005   // Subtle swirl effect

// Physics
damping = 0.92              // 8% energy loss per frame
bounce = 0.6                // 60% velocity retained on wall bounce
repulsion_strength = 0.5    // Moderate particle repulsion
repulsion_distance = 2.0    // Particles repel within 2 pixels
collision_radius = 0.5      // Half-pixel collision radius
```

## Serial Command Interface

### Viewing Current Settings

Type `show` in the serial monitor to display all current settings:

```
========== CURRENT SETTINGS ==========

Accelerometer Sensitivity:
  ax_scale: 0.150
  ay_scale: 0.150
  az_scale: 0.050

Magnetometer Sensitivity:
  mx_scale: 0.080
  my_scale: 0.080
  mz_scale: 0.030

Gyroscope Sensitivity:
  gz_scale: 0.0050

Physics Parameters:
  damping: 0.920
  bounce: 0.600
  repulsion_strength: 0.500
  repulsion_distance: 2.00
  collision_radius: 0.50

======================================
```

### Changing Parameters

Use the `set` command to adjust any parameter in real-time:

```
set <parameter_name> <value>
```

#### Examples:

**Increase accelerometer response:**
```
set ax_scale 0.3
set ay_scale 0.3
```

**Make magnetic attraction stronger:**
```
set mx_scale 0.15
set my_scale 0.15
```

**Add more gyroscope swirl:**
```
set gz_scale 0.01
```

**Reduce damping (particles move faster):**
```
set damping 0.98
```

**Increase wall bounciness:**
```
set bounce 0.9
```

**Make particles repel more strongly:**
```
set repulsion_strength 1.0
set repulsion_distance 3.0
```

**Decrease particle collision size:**
```
set collision_radius 0.3
```

## Physics Algorithm Explained

### Force Application Order

Each frame, the following forces are calculated and applied:

1. **External Sensor Forces**
   - Gravity from accelerometer (per-axis scaled)
   - Magnetic attraction toward magnetic field center
   - Gyroscopic rotation around magnetic center

2. **Inter-Particle Repulsion**
   - For each pair of particles, calculate distance
   - If within `repulsion_distance`, apply inverse-square repulsion
   - Force = `repulsion_strength / distance²`

3. **Hard Collision Resolution**
   - For each pair of particles, check if overlapping (distance < 2 × `collision_radius`)
   - Calculate collision normal and relative velocity
   - Apply elastic collision impulse
   - Physically separate overlapping particles

4. **Velocity Damping**
   - Apply air resistance: `velocity *= damping`

5. **Position Update**
   - Update position: `position += velocity × dt`

6. **Boundary Collision**
   - Check wall collisions (0-15 range)
   - Reverse and scale velocity: `velocity *= -bounce`

### Why This Prevents Clustering

**Problem:** Without inter-particle forces, all particles are attracted to the same magnetic center point, causing them to pile up.

**Solution:**
1. **Repulsion Forces**: As particles approach each other, the repulsion force increases with the inverse square of distance (like electromagnetic repulsion)
2. **Hard Collisions**: When particles actually touch, they bounce off each other, exchanging momentum
3. **Combined Effect**: Particles spread out around the magnetic center instead of collapsing to a single point

### Performance

- **Collision Detection**: O(n²) algorithm for 25 particles = 300 pair checks per frame
- **Update Rate**: 50 Hz (every 20ms)
- **Impact**: Minimal - MCU has plenty of headroom (only 16.9% flash, 26.2% RAM used)

## Tuning Tips

### For Different Effects

**Slow, Fluid Motion (like viscous liquid):**
```
set damping 0.98
set repulsion_strength 0.3
set bounce 0.4
```

**Fast, Bouncy Motion (like gas molecules):**
```
set damping 0.85
set repulsion_strength 1.0
set bounce 0.9
```

**Strong Magnetic Attraction:**
```
set mx_scale 0.2
set my_scale 0.2
set repulsion_strength 0.8  # Need higher repulsion to prevent collapse
```

**Gravity-Dominated (particles fall with tilt):**
```
set ax_scale 0.4
set ay_scale 0.4
set mx_scale 0.02  # Reduce magnetic attraction
```

**Swirling Vortex (gyro-dominated):**
```
set gz_scale 0.02
set mx_scale 0.15  # Need attraction to center for vortex
set damping 0.95   # Reduce damping for fluid motion
```

### Sensitivity Balancing

The three sensor systems compete for influence:
- **Accelerometer**: Pushes particles in direction of tilt
- **Magnetometer**: Pulls particles toward a center point
- **Gyroscope**: Creates rotational motion around center

Balance them for different behaviors:
- **Equal weights**: Chaotic, reactive to all sensors
- **Accel dominant**: Acts like a tilt maze
- **Mag dominant**: Particles cluster around varying center point
- **Gyro dominant**: Swirling, vortex-like motion

## Code Structure

### Key Functions

```cpp
void updateParticles()          // Apply sensor-based forces
void applyInterParticleForces() // Apply repulsion between particles
void resolveParticleCollisions() // Handle elastic collisions
void renderParticles()          // Draw particles to display buffer
```

### Settings Structure

```cpp
struct SensorSettings {
    float accel_x_scale, accel_y_scale, accel_z_scale;
    float mag_x_scale, mag_y_scale, mag_z_scale;
    float gyro_z_scale;
    float damping, bounce;
    float repulsion_strength, repulsion_distance;
    float collision_radius;
};
```

## Memory Usage

With all new features:
- **Flash**: 22,132 bytes (16.9% of 128KB)
- **RAM**: 4,286 bytes (26.2% of 16KB)

Plenty of room for additional features!

## Future Enhancements

Possible future additions:
- **Particle trails**: Leave fading trails behind moving particles
- **Variable particle mass**: Different particles respond differently to forces
- **Particle spawning/despawning**: Create/destroy particles dynamically
- **Color coding**: Different colors based on velocity or position
- **Save/load presets**: Store favorite settings in EEPROM
- **Auto-tuning mode**: Automatically adjust based on sensor ranges

## Troubleshooting

**Particles still clustering?**
- Increase `repulsion_strength` (try 1.0 or higher)
- Increase `repulsion_distance` (try 3.0 or 4.0)
- Reduce `mag_x_scale` and `mag_y_scale` (magnetic attraction might be too strong)

**Particles too chaotic/jittery?**
- Increase `damping` (try 0.95-0.98)
- Decrease `repulsion_strength` (try 0.2-0.3)
- Reduce sensor scales across the board

**Particles not responding to sensors?**
- Increase the relevant sensor scales (accel/mag/gyro)
- Check that sensors are properly initialized (watch startup messages)

**Particles moving too slowly?**
- Decrease `damping` (try 0.85-0.90)
- Increase sensor scales
- Increase `bounce` for more energetic wall collisions

---

*Created: October 2025*  
*Platform: AVR128DB48 @ 24MHz*  
*Framework: Arduino (DxCore)*



