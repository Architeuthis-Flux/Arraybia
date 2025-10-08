# Testing the New MXC4005XC_v2 Driver

## What's Different

The `MXC4005XC_v2` driver is a **complete rewrite from scratch** with these principles:

1. ✅ **ONLY follows documented datasheet behavior** - zero assumptions
2. ✅ **Verifies all register writes** - reads back to confirm they worked
3. ✅ **Detailed comments with page references** - every operation cites the datasheet
4. ✅ **Minimal assumptions about reset values** - reads registers before modifying
5. ✅ **Better error handling** - fails fast if OTP doesn't load or writes fail

## Key Improvements

### 1. Register Write Verification
```cpp
// Old driver: Write and hope it worked
writeRegister(REG, value);

// New driver: Write and VERIFY it worked
writeRegister(REG, value);
delay(10);
uint8_t readback = readRegister(REG);
if (readback != expected) {
    return false;  // Register not accepting writes!
}
```

### 2. Read-Modify-Write Pattern
```cpp
// Old driver: Assume reset values
writeRegister(CONTROL, 0x00);

// New driver: Read current state first
uint8_t ctrl = readControl();  // Don't assume reset state
ctrl &= ~BIT_TO_CLEAR;         // Modify only what we need
ctrl |= BIT_TO_SET;
writeRegister(CONTROL, ctrl);
```

### 3. Better I2C Protocol
```cpp
// Follows datasheet Figure 9: I2C protocol exactly
// Uses repeated START as documented
Wire.endTransmission(false);  // Repeated START, not STOP
```

## How to Test

### Option 1: Quick Test with test_mxc_v2.cpp

This test file will run through 10 diagnostic tests to identify exactly what's working and what's not.

**Steps:**
```bash
# 1. Temporarily rename current main file
mv src/arraybia.cpp src/arraybia.cpp.backup

# 2. Copy test file to src directory
cp test_mxc_v2.cpp src/arraybia.cpp

# 3. Compile and upload
pio run --target upload

# 4. Monitor output
pio device monitor
```

**Expected Output:**

The test will show you:
- ✅ Is I2C working?
- ✅ What is Device ID?
- ✅ Is OTP loading?
- ✅ Are register writes being accepted?
- ✅ What do raw registers read?
- ✅ Is temperature sensible?
- ✅ Are acceleration values stuck at -2.0g or varying?

### Option 2: Integrate into Existing Code

Modify `src/arraybia.cpp` to use the new driver:

```cpp
// At top of file, change:
// #include "MXC4005XC.h"
#include "MXC4005XC_v2.h"

// Change object declaration:
// MXC4005XC accelerometer(0x15);
MXC4005XC_v2 accelerometer(0x15);

// API is compatible, so rest of code should work as-is
```

Then compile normally:
```bash
pio run --target upload
pio device monitor
```

## Diagnostic Tests Explained

### TEST 1: I2C Connection
- Sends I2C address and checks for ACK
- If fails: Wiring issue or wrong address

### TEST 2: Device ID (0x0E)
- Should read 0x02
- If wrong: Different chip or communication issue

### TEST 3: Who Am I (0x0F)
- Factory version code
- Just informational

### TEST 4: OTP Status Before Init
- Checks if OTP already loaded at power-up
- Shows timing of OTP loading

### TEST 5: Initialization
- Waits up to 500ms for OTP to load
- Configures CONTROL register
- Verifies writes succeeded
- **This is where previous driver failed**

### TEST 6: Register Values After Init
- Shows what registers actually contain
- **If DETECTION still reads 0x00, writes are being ignored!**
- **If CONTROL doesn't match what we wrote, configuration failed**

### TEST 7: Temperature
- Should read 15-35°C in normal room
- If -50°C or other extreme: Register reading wrong data
- Proves I2C communication is working

### TEST 8: Raw Register Dump
- Reads bytes directly from 0x03-0x08
- **If all 0x80, sensor not measuring**
- Should see varying values

### TEST 9: Raw Acceleration
- Reads and interprets 12-bit values
- **If all -2048 (0x800), sensor stuck**
- Should see actual measurements

### TEST 10: Acceleration in g
- Converts to engineering units
- **Final verdict: Does sensor work?**

## What to Look For

### ✅ SUCCESS Indicators:
- Status shows OTP loaded (bit 4 = 1)
- Control register reads back what we wrote
- Detection register NOT stuck at 0x00
- Temperature in reasonable range (15-35°C)
- Raw values NOT all 0x80
- Acceleration values change when you tilt the board

### ❌ FAILURE Indicators:
- OTP never loads (timeout after 500ms)
- Register writes not sticking (readback != written)
- Detection always reads 0x00
- Temperature is -50°C or other extreme
- Raw values stuck at 0x80 0x00
- Acceleration stuck at -2.0g

## Possible Outcomes

### Outcome 1: Everything Works! 🎉
- New driver fixed the problem
- OTP loads, writes stick, sensor measures

### Outcome 2: Registers Still Not Accepting Writes 
- DETECTION reads 0x00 after writing 0x10
- CONTROL doesn't match what we wrote
- **Indicates a fundamental communication or chip issue**
- Possible causes:
  - Chip is in a locked/protected state
  - Wrong chip variant
  - Hardware problem

### Outcome 3: OTP Never Loads
- Status bit 4 stays 0 after 500ms
- **Indicates OTP memory failure or wrong chip**
- Sensor cannot work without OTP calibration

### Outcome 4: Writes Work But Sensor Still Stuck
- Registers accept configuration
- But acceleration still reads -2.0g
- **Indicates sensor element failure or wrong initialization sequence**

## Next Steps Based on Results

**If Test Passes:**
- Replace old driver with new one permanently
- Update documentation
- Victory! 🎉

**If Registers Not Accepting Writes:**
- Try reading factory register 0x19 (FSRE bit)
- Check if there's a write-enable sequence needed
- Verify chip marking matches datasheet

**If OTP Won't Load:**
- Check power supply voltage (should be 1.8-3.6V)
- Try power cycling the entire board
- May need to contact MEMSIC support

**If Sensor Element Not Working:**
- Check for physical damage
- Verify this is actually an MXC4005XC
- May need different initialization sequence for this variant

## Restoring Original Code

```bash
# Restore backup
mv src/arraybia.cpp.backup src/arraybia.cpp

# Or just delete the test
rm src/arraybia.cpp
# Then recreate your original file
```

## Summary

This new driver will **definitively tell us** if the problem is:
1. Software (initialization sequence) ← We can fix
2. Communication (register writes failing) ← Hardware/config issue
3. Hardware (sensor element dead) ← Need new chip
4. Documentation (wrong datasheet) ← Need correct datasheet

Run the test and let's see what it reveals!

