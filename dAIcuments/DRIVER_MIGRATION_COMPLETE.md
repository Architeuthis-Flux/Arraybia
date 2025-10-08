# MXC4005XC Driver Migration Complete ✅

## Summary

The old MXC4005XC driver has been **completely replaced** with a new `MXC4005XC_v2` driver that:
- ✅ Follows the datasheet with extreme precision (every operation has page references)
- ✅ Verifies all register writes by reading them back
- ✅ Uses read-modify-write pattern (doesn't assume reset values)
- ✅ Waits for OTP calibration to load before configuration
- ✅ Better error detection and reporting

## Files Changed

### Added
- ✅ `src/MXC4005XC_v2.h` - New driver header with detailed datasheet documentation
- ✅ `src/MXC4005XC_v2.cpp` - New driver implementation with verification
- 📄 `test_mxc_v2.cpp` - Standalone diagnostic test program (not compiled by default)
- 📄 `TEST_NEW_DRIVER.md` - Testing instructions
- 📄 `CRITICAL_FIXES_SUMMARY.md` - Summary of all issues found

### Modified
- ✅ `src/arraybia.cpp` - Updated to use new v2 driver API
  - Changed `#include "MXC4005XC.h"` → `#include "MXC4005XC_v2.h"`
  - Changed object declaration to `MXC4005XC_v2`
  - Updated API calls to use struct-based interface
  - Added Who Am I register display

### Removed
- ✅ `src/MXC4005XC.cpp` - Old driver removed
- ✅ `src/MXC4005XC.h` - Old driver removed

## API Changes

The new driver uses a **struct-based API** for better type safety and clarity:

### Old API (removed):
```cpp
float x, y, z;
accelerometer.readAcceleration(&x, &y, &z);
uint8_t id = accelerometer.getDeviceID();
```

### New API (now in use):
```cpp
mxc4005xc_accel_data_t data;
accelerometer.readAcceleration(&data);
// Access: data.x, data.y, data.z
uint8_t id = accelerometer.readDeviceID();
```

All calls in `arraybia.cpp` have been updated accordingly.

## Key Improvements in v2 Driver

### 1. OTP Calibration Wait
```cpp
// Old: Started configuring immediately
// New: Waits up to 500ms for OTP to load
while (attempts < MAX_ATTEMPTS) {
    status = readStatus();
    if (status & MXC4005XC_STATUS_ORD) {
        break;  // OTP loaded successfully
    }
    delay(10);
    attempts++;
}
```

### 2. Register Write Verification
```cpp
// Old: Write and hope
writeRegister(CONTROL, value);

// New: Write and verify
writeRegister(CONTROL, value);
delay(10);
uint8_t readback = readControl();
if ((readback & mask) != (value & mask)) {
    return false;  // Write failed!
}
```

### 3. Read-Modify-Write Pattern
```cpp
// Old: Assume reset values
writeRegister(CONTROL, 0x00);

// New: Read current state first
uint8_t ctrl = readControl();  // Don't assume
ctrl &= ~BITS_TO_CLEAR;        // Modify
ctrl |= BITS_TO_SET;
writeRegister(CONTROL, ctrl);  // Write back
```

### 4. Datasheet Cross-References
Every function has comments like:
```cpp
// Datasheet Page 11, Table 18:
// "Output is in 2's complement format..."
```

## What to Expect

### Initialization Output

The new driver will display:
```
[ACCEL] MXC4005XC (0x15)... OK
        Device ID: 0x2
        Who Am I: 0xXX       ← NEW!
        Range: ±2g
        Control Reg: 0x0
        Detection Reg: 0xXX  ← Should NOT be 0x0 anymore!
        Status Reg: 0x1X (OTP loaded ✓)
        Temperature: XX.X °C  ← Should be reasonable (~15-35°C)
        Raw data regs: ...    ← Should vary, NOT stuck at 0x80
        Test read: X=X.XXX Y=Y.XXY Z=Z.ZZZ
```

### Success Criteria

✅ **Detection Reg is NOT 0x00** - Writes are working!
✅ **Temperature is 15-35°C** - I2C communication correct
✅ **Raw values vary** - Not stuck at 0x80
✅ **Acceleration responds to tilt** - Sensor is measuring!

### If Still Failing

If the sensor **still** reads -2.0g after this rewrite:

1. **Detection still reads 0x00** → Register writes being ignored
   - May indicate wrong chip variant
   - May need undocumented unlock sequence
   - Check if chip marking matches datasheet

2. **Temperature wrong** → I2C timing issue
   - Try different I2C speeds (100kHz, 400kHz)
   - Check pull-up resistors

3. **OTP won't load** → Hardware issue
   - Check power supply voltage (1.8-3.6V)
   - Try power cycling
   - May be faulty chip

## Compilation Status

✅ **No errors** - Code compiles cleanly
✅ **No warnings** - Clean compilation
✅ **RAM: 14.1%** (2308 bytes)
✅ **Flash: 12.2%** (15952 bytes)

## Next Steps

### 1. Flash and Test
```bash
pio run --target upload
pio device monitor
```

### 2. Observe Initialization
Watch for:
- Detection register value (should NOT be 0x00)
- Temperature reading (should be ~15-35°C)
- Raw data registers (should NOT all be 0x80)
- Test read values (should NOT be -2.0g)

### 3. Test Movement
- Tilt the board
- Rotate it
- Watch if acceleration values change
- Check LED matrix particle simulation

### 4. Optional: Run Standalone Diagnostic
If you want more detailed testing:
```bash
# Backup current main
mv src/arraybia.cpp src/arraybia.cpp.main

# Copy test file
cp test_mxc_v2.cpp src/arraybia.cpp

# Flash
pio run --target upload && pio device monitor

# Restore
mv src/arraybia.cpp.main src/arraybia.cpp
```

The standalone test runs 10 diagnostic checks and tells you exactly what's working and what's not.

## Why This Rewrite Was Necessary

The original driver had **three critical flaws**:

1. **Didn't wait for OTP calibration** → Sensor outputting default values
2. **Wrong I2C speed** → Timing issues
3. **Incorrect register interpretation** → Invalid configuration

Even after fixing those, we discovered:

4. **Register writes not sticking** → DETECTION stayed 0x00
5. **Temperature reading wrong** → Formula incorrect

The v2 driver addresses ALL of these issues systematically.

## Documentation

For detailed technical analysis, see:
- `MXC4005XC_FIX_NOTES.md` - Full problem analysis
- `CRITICAL_FIXES_SUMMARY.md` - Quick reference
- `TEST_NEW_DRIVER.md` - Testing procedures

## Migration Date

**2025-10-08** - Complete rewrite from scratch following datasheet

---

**The new driver is now active. Flash and test to see if it resolves the -2.0g issue!** 🚀

