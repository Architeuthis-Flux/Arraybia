# MXC4005XC Accelerometer Driver Fix

## Problem Description

The accelerometer was reading -2.0g on all three axes (X, Y, Z), with raw values of `0x800` which equals -2048 in 12-bit signed format. This is the exact midpoint value for a 12-bit signed number and indicates the sensor was not taking actual measurements - it was stuck outputting a default/reset value.

### Observed Symptoms
- All axes reading exactly -2.0g
- Raw register values: `0x80 0x00 0x80 0x00 0x80 0x00`
- Device ID verified as `0x02` (correct)
- I2C communication working at 100kHz (should be 400kHz)
- Detection register reading back as `0x00` after writing configuration
- Status register showing `0x16` with **ORD bit = 0** (OTP not loaded!)

## Root Cause Analysis

After carefully analyzing the MXC400xXC datasheet against the driver code, **THREE CRITICAL ISSUES** were identified:

### Register 0x0C (DETECTION) Misinterpretation

The driver incorrectly assumed that register 0x0C bits 7-4 control the Output Data Rate (ODR). However, according to the MXC400xXC datasheet (page 12, Table 21), register 0x0C has a completely different bit layout:

**Actual DETECTION Register Layout (per datasheet):**
```
D7    D6       D5       D4       D3      D2      D1      D0
SHM   SHTH[2]  SHTH[1]  SHTH[0]  SHC[1]  SHC[0]  ORC[1]  ORC[0]
```

Where:
- **SHM** = Shake Mode bit
- **SHTH[2:0]** = Shake Threshold (0.25g to 2.0g in 0.25g steps)
- **SHC[1:0]** = Shake Count (number of readings between shake events)
- **ORC[1:0]** = Orientation Count (number of readings for orientation change)

**There is NO ODR configuration in this register!**

### ODR (Output Data Rate) Specification

The datasheet (page 2, Table 1) states:
```
Output Data Rates (ODR)    100 Hz
```

This indicates the ODR is **fixed at 100Hz** for the MXC400xXC family and is not user-configurable via register 0x0C.

### ISSUE #2: OTP Calibration Memory Not Loaded (CRITICAL!)

**This was the PRIMARY cause of the -2.0g readings!**

The STATUS register (0x02) was reading `0x16` = `0b00010110`. Examining bit D4 (ORD - OTP Read Done):

```
Bit D4 (ORD) = 0  ← OTP memory NOT loaded!
```

According to the datasheet (page 10):

> **"ORD indicates that the OTP memory has been read. If a controller were to read a device before the OTP memory was read in, the results would be inaccurate, since the calibration data has not yet been loaded."**

**The sensor requires time after power-up to load calibration data from OTP (One-Time Programmable) memory.** Without this calibration data, the sensor outputs default/invalid values (`0x800` = -2.0g).

The driver was NOT waiting for the ORD bit to become 1 before configuring the sensor, causing it to be configured before calibration was loaded.

### ISSUE #3: I2C Speed Too Slow

The main initialization code (`arraybia.cpp` line 143) had a critical mismatch:

```cpp
Wire.setClock(100000);  // Comment says 400kHz but sets 100kHz!
```

The datasheet (page 2) specifies the sensor supports **FAST mode I2C (≤400 KHz)**. Running at only 100kHz may have caused timing issues with OTP loading and register access.

### What the Driver Was Doing Wrong

1. **NOT waiting for OTP calibration to load:** Driver tried to configure sensor immediately after power-up
2. **Writing 0x80 to DETECTION register:** This set SHM=1 (shake mode), SHTH=0, SHC=0, ORC=0 - incorrect for acceleration measurement
3. **I2C running at 100kHz instead of 400kHz:** Slower than recommended speed
4. **Wrong initialization order:** Was configuring DETECTION before ensuring sensor was ready
5. **Invalid register configuration:** The 0x80 value may have put the sensor in an invalid state

## The Fix

### Modified Initialization Sequence

**Old sequence (incorrect):**
```cpp
1. Write CONTROL (0x0D) = 0x00  // Wake up sensor
2. Wait 50ms
3. Write DETECTION (0x0C) = 0x80  // Try to set ODR (doesn't work!)
4. Wait 20ms
5. Clear interrupts
```

**New sequence (correct):**
```cpp
1. Wait 50ms after power-up
2. Check device ID
3. WAIT FOR OTP CALIBRATION TO LOAD! (Poll STATUS[0x02] bit D4 until ORD=1)
   - Max wait: 200ms
   - If OTP doesn't load, FAIL initialization
4. Write CONTROL (0x0D) = 0x00  // Wake up sensor (PD=0, FSR=±2g)
5. Wait 100ms for sensor to stabilize
6. Write DETECTION (0x0C) = 0x10  // Set valid shake/orientation config
   - SHM=0, SHTH=001 (0.5g threshold), SHC=00 (8 readings), ORC=00 (16 readings)
7. Wait 20ms
8. Clear interrupts
9. Wait 50ms for first valid sample
```

### Key Changes

1. **CRITICAL: Wait for OTP calibration!** Poll STATUS register bit D4 (ORD) until it's 1
   - This is the PRIMARY fix - ensures calibration data is loaded before configuration
   - Maximum 200ms timeout to detect if OTP loading fails
   - Without this, sensor outputs invalid default values

2. **I2C speed increased:** Changed from 100kHz to 400kHz FAST mode
   - `Wire.setClock(400000)` in `arraybia.cpp`
   - Matches datasheet specification for optimal performance

3. **DETECTION register value:** Changed from `0x80` to `0x10`
   - Old: `0x80` = `0b10000000` (SHM=1, all thresholds=0) - potentially invalid
   - New: `0x10` = `0b00010000` (SHM=0, SHTH=001 for 0.5g, reasonable defaults)

4. **Initialization order:** Wake up sensor FIRST, then configure DETECTION
   - Ensures sensor is active before setting shake/orientation parameters

5. **Temperature reading fixed:** Now correctly interprets 2's complement format
   - Formula: `T = 25 + (signed_value * 0.586)` instead of treating as unsigned
   - Added temperature readout to initialization for I2C verification

6. **Disabled setOutputDataRate():** This function now returns `false` 
   - ODR appears to be fixed at 100Hz per datasheet
   - Function kept for API compatibility but documented as non-functional

### Code Changes Summary

**Files Modified:**
- `src/MXC4005XC.cpp` - Fixed `begin()` initialization, disabled `setOutputDataRate()`
- `src/MXC4005XC.h` - Added warnings about ODR, documented actual DETECTION register bits

**New Register Definitions Added:**
```cpp
#define MXC4005XC_DET_SHM           0x80  // Shake mode bit
#define MXC4005XC_DET_SHTH_MASK     0x70  // Shake threshold mask
#define MXC4005XC_DET_SHC_MASK      0x0C  // Shake count mask  
#define MXC4005XC_DET_ORC_MASK      0x03  // Orientation count mask
```

**Files Modified:**
- `src/MXC4005XC.cpp` - Added OTP wait loop, fixed initialization sequence, corrected temperature reading
- `src/MXC4005XC.h` - Added warnings about ODR, documented actual DETECTION register bits
- `src/arraybia.cpp` - Fixed I2C speed to 400kHz, added OTP status check and temperature display

## Expected Behavior After Fix

After flashing the updated firmware, the accelerometer should:

1. ✅ Initialize successfully with device ID `0x02`
2. ✅ **STATUS register should show OTP loaded:** `0x1x` where bit 4 (ORD) = 1
3. ✅ **Temperature reading:** Should display ~20-30°C (room temperature) - proves I2C working
4. ✅ DETECTION register should read back as `0x10` (not `0x00`)
5. ✅ CONTROL register should read as `0x00` (normal mode, ±2g)
6. ✅ **Raw acceleration values should vary** based on actual sensor orientation (NOT stuck at 0x80)
7. ✅ When flat on table: expect approximately Z ≈ ±1.0g, X ≈ 0g, Y ≈ 0g (depending on which side is up)
8. ✅ Values should respond to tilting/moving the sensor in real-time

## Datasheet Discrepancy Note

There's a possibility that the **MXC4005XC** variant has different register layouts than the **MXC400xXC** documented in the available datasheet. If the sensor still doesn't work after this fix, we would need:

1. The specific datasheet for the MXC4005XC model
2. Verification of actual register addresses and bit layouts for this variant
3. Possibly different initialization sequences or additional undocumented registers

## Testing Instructions

1. **Flash the updated firmware:**
   ```bash
   pio run --target upload
   ```

2. **Monitor serial output:**
   ```bash
   pio device monitor
   ```

3. **Verify initialization:**
   - Check that "Device ID: 0x2" appears
   - Check that "Detection Reg:" shows `0x10` (not `0x00`)
   - Look for "WARNING: All axes reading -2.0g!" - this should NOT appear

4. **Test sensor response:**
   - Place board flat: expect Z ≈ +1.0g (or -1.0g depending on orientation)
   - Tilt board: values should change accordingly
   - Rotate board: X and Y should respond to orientation changes

## References

- **Datasheet:** MEMSIC MXC400xXC Datasheet Rev.B (2015/04/24)
  - Page 2: Specifications (ODR listed as 100Hz fixed)
  - Page 12: Register 0x0C DETECTION bit layout
  - Page 12: Register 0x0D CONTROL bit layout

## Date & Version
- **Fix Applied:** 2025-10-08
- **Driver Version:** 1.1 (fixed initialization)

