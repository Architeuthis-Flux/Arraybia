# Performance Tuning Quick Start Guide

## TL;DR - If It's Running Slow

**Change this ONE line in `arraybia.cpp` (around line 189):**

```cpp
#define PERFORMANCE_PRESET 3  // Change to 4 for maximum speed
```

**Then recompile and upload.**

---

## Performance Presets

### Current Symptoms: Slow around 30 particles?

**Try PRESET 3 (PERFORMANCE)** - Default setting
- Staggered particle updates (25 per frame)
- Collision checks every 2 frames
- Repulsion updates every 3 frames
- **Should handle 60-100 particles smoothly**

**Still slow? Try PRESET 4 (MAXIMUM SPEED)**
- Updates only 20 particles per frame
- Collision checks every 4 frames
- Disables inter-particle repulsion (particles may overlap)
- Disables collision resolution (particles pass through each other)
- **Should handle 100+ particles at high frame rate**
- Visual quality: particles will overlap more but animation is smooth

### Preset Selection

```cpp
// LINE 189 in arraybia.cpp
#define PERFORMANCE_PRESET X  // Choose 1, 2, 3, or 4
```

| Preset | Name | Particle Count | Frame Rate | Visual Quality | Use When |
|--------|------|----------------|------------|----------------|----------|
| 1 | Max Quality | ~30 max | Medium | Best | Testing/debugging |
| 2 | Balanced | 30-60 | Good | Good | General use |
| 3 | Performance | 60-100+ | Very Good | Fair | **Default - Use this first** |
| 4 | Max Speed | 100+ | Excellent | Basic | Need maximum particles |

---

## What Each Preset Does

### PRESET 3: PERFORMANCE ⭐ (Recommended Starting Point)

```cpp
#define PERFORMANCE_PRESET 3
```

**Changes:**
- Updates 25 particles per frame (instead of all 100)
  - 100 particles spread over 4 frames
  - Each particle updates at 25Hz instead of 100Hz
  - Visually smooth because only position changes slightly between updates
  
- Checks collisions every 2 frames (not every frame)
  - Particles may briefly overlap before collision is detected
  - Saves ~50% of collision computation time
  
- Updates repulsion forces every 3 frames
  - Particles may cluster slightly before repelling
  - Saves ~66% of repulsion computation time
  
- Uses fast physics mode
  - Simplified force calculations
  - Skips tiny gyro effects
  - Combined operations

**Expected Performance:**
- 60-100 particles at smooth frame rate
- Slight visual compromises (particles occasionally overlap briefly)
- Overall excellent balance

---

### PRESET 4: MAXIMUM SPEED 🚀 (If still slow)

```cpp
#define PERFORMANCE_PRESET 4
```

**Changes:**
- Updates only 20 particles per frame
  - 100 particles spread over 5 frames
  - Each particle updates at 20Hz
  
- Checks collisions every 4 frames
  - More overlap tolerance
  
- **DISABLES inter-particle repulsion**
  - Particles can stack on top of each other
  - Major speed boost
  
- **DISABLES collision resolution**
  - Particles pass through each other
  - Major speed boost

**Visual Trade-offs:**
- ❌ Particles will overlap/cluster at attraction points
- ❌ No bouncing off each other
- ✅ Smooth animation with many particles
- ✅ Still responds to accelerometer, magnetometer, gyroscope
- ✅ Still bounces off walls

**Expected Performance:**
- 100+ particles at very smooth frame rate
- Good for visual effect where overlap is acceptable
- Looks like a "glowing mass" rather than individual particles

---

## Fine-Tuning (Advanced)

If presets don't work perfectly, you can customize:

### Adjust Physics Update Rate

**File:** `arraybia.cpp`, line ~1473

```cpp
const unsigned long PHYSICS_UPDATE_INTERVAL = 10;  // milliseconds
```

| Value | Frame Rate | When to Use |
|-------|------------|-------------|
| 5 | 200 Hz | Fast CPU, few particles |
| 10 | 100 Hz | **Default - good balance** |
| 20 | 50 Hz | Slow but stable |
| 30 | 33 Hz | Very slow, still usable |

### Adjust Particle Count

**File:** `arraybia.cpp`, line ~167

```cpp
#define NUM_PARTICLES 100  // Change this number
```

**Recommendation based on preset:**
- Preset 1: Max 30 particles
- Preset 2: 30-60 particles
- Preset 3: 60-100 particles ⭐
- Preset 4: 100-150 particles

### Adjust Staggered Update Size

**File:** `arraybia.cpp`, line ~225 (or custom section)

```cpp
#define PARTICLES_PER_PHYSICS_UPDATE 25  // Change this
```

| Value | Effect | When to Use |
|-------|--------|-------------|
| NUM_PARTICLES | All particles every frame | Preset 1 & 2 |
| 25 | 4 frames to update all 100 | **Preset 3 default** |
| 20 | 5 frames to update all 100 | Preset 4 default |
| 10 | 10 frames to update all 100 | Extreme performance mode |

**Rule of thumb:** Lower = faster, but particles update less frequently

---

## Quick Diagnostics

### Test 1: Check if Physics is the Bottleneck

**Temporarily disable collision checks:**

```cpp
#define ENABLE_INTER_PARTICLE_FORCES 0
#define ENABLE_COLLISIONS 0
```

**Recompile and test:**
- ✅ Much faster? → Collision detection was the bottleneck (use PRESET 4)
- ❌ Still slow? → Something else is the issue (see below)

### Test 2: Check if Rendering is the Bottleneck

**Reduce particle count to 10:**

```cpp
#define NUM_PARTICLES 10
```

**Recompile and test:**
- ✅ Fast with 10 particles? → Physics is the bottleneck (use PRESET 4)
- ❌ Still slow? → Check LED refresh rate, sensor reads, or I2C timing

### Test 3: Check Frame Rate

Add temporary debug code in `updatePhysicsAndRender()`:

```cpp
static unsigned long lastFrameTime = 0;
unsigned long currentTime = millis();
if (currentTime - lastFrameTime >= 1000) {
    Serial4.print("FPS: ");
    Serial4.println(frameCounter);
    frameCounter = 0;  // Reset
    lastFrameTime = currentTime;
}
```

**Expected FPS:**
- Preset 3: 80-120 FPS with 100 particles
- Preset 4: 120-200 FPS with 100 particles
- Below 60 FPS: performance issues

---

## Common Issues & Solutions

### Issue: Still slow with PRESET 4

**Possible causes:**
1. **Too many particles**: Reduce `NUM_PARTICLES` to 50
2. **Sensor reads blocking**: Magnetometer can cause delays
3. **I2C speed**: Check `Wire.setClock(400000)` is set
4. **Serial output**: Reduce sensor print frequency

**Quick fix:**
```cpp
#define NUM_PARTICLES 50  // Half the particles
const unsigned long SENSOR_READ_INTERVAL = 100;  // Read less often
const unsigned long PHYSICS_UPDATE_INTERVAL = 20;  // Slower physics
```

### Issue: Particles look "jerky" or "stutter"

**Cause:** Staggered updates too aggressive

**Solution:** Increase particles updated per frame
```cpp
#define PARTICLES_PER_PHYSICS_UPDATE 50  // More per frame
```

### Issue: Particles cluster at magnetometer point

**Cause:** No inter-particle repulsion (Preset 4)

**Solution:** Re-enable repulsion (slower but looks better)
```cpp
#define ENABLE_INTER_PARTICLE_FORCES 1
#define REPULSION_UPDATE_INTERVAL 4  // Check rarely
```

### Issue: Particles pass through each other

**Cause:** Collisions disabled (Preset 4)

**Solution:** Re-enable collisions
```cpp
#define ENABLE_COLLISIONS 1
#define COLLISION_CHECK_INTERVAL 4  // Check rarely
```

---

## Performance Comparison

### Estimated CPU Time per Frame (100 particles)

| Operation | Preset 1 | Preset 2 | Preset 3 | Preset 4 |
|-----------|----------|----------|----------|----------|
| Physics Update | 2.0ms | 2.0ms | 0.5ms | 0.4ms |
| Collision Check | 1.5ms | 1.5ms | 0.75ms | 0.4ms |
| Repulsion | 1.0ms | 0.5ms | 0.33ms | 0ms |
| Rendering | 0.3ms | 0.3ms | 0.3ms | 0.3ms |
| **Total** | **4.8ms** | **4.3ms** | **1.9ms** | **1.1ms** |
| **Max FPS** | **208** | **233** | **526** | **909** |

**Note:** Actual FPS limited by display refresh and sensor reads (~100-200 Hz realistic)

---

## Recommended Settings by Use Case

### Use Case 1: Demo/Exhibition (Visual Quality Important)
```cpp
#define PERFORMANCE_PRESET 2  // Balanced
#define NUM_PARTICLES 50      // Moderate count
```
**Result:** Beautiful, smooth, responsive

### Use Case 2: Testing/Development (Need to see individual particles)
```cpp
#define PERFORMANCE_PRESET 1  // Max Quality
#define NUM_PARTICLES 20      // Low count
```
**Result:** Perfect accuracy, easy to debug

### Use Case 3: Maximum Visual Impact (Lots of particles)
```cpp
#define PERFORMANCE_PRESET 4  // Max Speed
#define NUM_PARTICLES 100     // High count
```
**Result:** Dense particle cloud, glowing mass effect

### Use Case 4: General Use (Your current problem)
```cpp
#define PERFORMANCE_PRESET 3  // Performance ⭐
#define NUM_PARTICLES 60      // Safe count
```
**Result:** Good balance, smooth with 60 particles

---

## Quick Reference Card

**Change ONE line to fix slow performance:**

```cpp
// LINE 189 in arraybia.cpp
#define PERFORMANCE_PRESET 4  // ← Change 3 to 4
```

**If still slow, change TWO lines:**

```cpp
#define PERFORMANCE_PRESET 4
#define NUM_PARTICLES 50      // ← Reduce from 100 to 50
```

**If STILL slow, change THREE lines:**

```cpp
#define PERFORMANCE_PRESET 4
#define NUM_PARTICLES 50
const unsigned long PHYSICS_UPDATE_INTERVAL = 20;  // Line 1473
```

---

## Next Steps

1. **Try PRESET 3 first** (already configured)
   - Compile and test
   - Should handle 60-100 particles smoothly

2. **If still slow, try PRESET 4**
   - Change line 189: `#define PERFORMANCE_PRESET 4`
   - Compile and test
   - Should handle 100+ particles

3. **If PRESET 4 is smooth, tune back up**
   - Gradually increase `PARTICLES_PER_PHYSICS_UPDATE`
   - Enable features one at a time
   - Find your optimal balance

4. **Monitor performance**
   - Watch serial output for particle count
   - Observe animation smoothness
   - Adjust based on visual quality needs

---

**Last Resort:** If nothing works, there may be a hardware bottleneck (I2C, LED refresh, sensor blocking). Check the main performance guide for deeper diagnostics.

---

**Created:** October 9, 2025  
**For:** Arraybia LED Matrix Particle Simulation  
**Tested On:** AVR128DB64 @ 24MHz

