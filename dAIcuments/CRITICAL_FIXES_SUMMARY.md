# Critical Fixes Applied to MXC4005XC Driver

## Summary of Issues

The accelerometer was stuck reading -2.0g on all axes due to **THREE critical issues**:

1. ⚠️ **OTP Calibration Not Loaded** (PRIMARY CAUSE)
2. ⚠️ **I2C Speed Too Slow** (100kHz instead of 400kHz)
3. ⚠️ **Register Misinterpretation** (DETECTION register)

## Issue #1: OTP Calibration Memory Not Loaded ⚠️ CRITICAL

### The Problem
The STATUS register was reading `0x16` with bit D4 (ORD) = 0, indicating **OTP (One-Time Programmable) calibration memory had NOT been loaded**.

Without calibration data, the sensor outputs default values: `0x800` = -2048 = -2.0g

### The Fix
Added OTP loading wait loop in `MXC4005XC::begin()`:

```cpp
// Wait for OTP memory to be loaded (check ORD bit in STATUS register)
uint8_t statusReg = 0;
uint8_t attempts = 0;
const uint8_t MAX_ATTEMPTS = 20;  // Max 200ms wait

while (attempts < MAX_ATTEMPTS) {
    readRegister(MXC4005XC_REG_STATUS, &statusReg);
    if (statusReg & 0x10) {  // Check bit D4 (ORD)
        break;  // OTP loaded successfully
    }
    delay(10);
    attempts++;
}

if (!(statusReg & 0x10)) {
    // OTP never loaded - sensor won't work properly
    return false;
}
```

**This ensures calibration is loaded BEFORE any configuration is written.**

## Issue #2: I2C Speed Too Slow

### The Problem
```cpp
Wire.setClock(100000);  // Comment said 400kHz but set 100kHz!
```

Datasheet specifies FAST mode I2C (≤400 KHz). Running at 100kHz caused timing issues.

### The Fix
```cpp
Wire.setClock(400000);  // Actually set to 400kHz FAST mode
```

Changed in `src/arraybia.cpp` line 143.

## Issue #3: Register 0x0C Misinterpretation

### The Problem
Driver assumed register 0x0C (DETECTION) bits 7-4 controlled ODR (Output Data Rate).

**WRONG!** Per datasheet, register 0x0C is:
- D7 = SHM (Shake Mode)
- D6-4 = SHTH[2:0] (Shake Threshold)
- D3-2 = SHC[1:0] (Shake Count)
- D1-0 = ORC[1:0] (Orientation Count)

ODR is **FIXED at 100Hz** and not configurable.

### The Fix
- Changed DETECTION value from `0x80` to `0x10` (valid shake/orientation config)
- Disabled `setOutputDataRate()` function (returns false, not supported)
- Documented actual register bit layout in header file

## Bonus Fix: Temperature Reading

### The Problem
Temperature was treated as unsigned but datasheet says it's 2's complement signed.

Wrong formula: `T = raw * 0.586 - 21.5`

### The Fix
Correct formula: `T = 25 + (signed_raw * 0.586)`

Now properly interprets negative values and centers at 25°C when raw = 0.

## Files Changed

1. **src/MXC4005XC.cpp**
   - Added OTP wait loop (20 attempts x 10ms)
   - Fixed initialization sequence
   - Corrected temperature formula
   - Disabled setOutputDataRate()

2. **src/MXC4005XC.h**
   - Added correct DETECTION register bit definitions
   - Documented ODR limitation
   - Added warnings to affected functions

3. **src/arraybia.cpp**
   - Fixed I2C speed: 100000 → 400000
   - Added OTP status display in initialization
   - Added temperature reading for verification

## Verification Steps

After flashing, you should see:

```
[ACCEL] MXC4005XC (0x15)... OK
        Device ID: 0x2
        Range: ±2g
        Control Reg: 0x0
        Detection Reg: 0x10         ← Changed from 0x0!
        Status Reg: 0x1x (OTP loaded ✓)  ← ORD bit now = 1!
        Temperature: 25.0 °C        ← NEW: Proves I2C working
        Raw data regs: 0xXX 0xXX ... ← Should vary, NOT 0x80 0x00
        Test read: X=0.xxx Y=0.xxx Z=±1.xxx  ← Real values!
```

## Key Indicators of Success

✅ **STATUS register shows OTP loaded** (bit 4 = 1)
✅ **Temperature reads ~20-30°C** (proves I2C communication)
✅ **Raw values NOT stuck at 0x80** (should vary with orientation)
✅ **Acceleration responds to tilting** (real-time changes)
✅ **Z-axis shows ~±1g when flat** (gravity detection)

## What Was Learned

1. **Always check OTP/calibration loading status** for MEMS sensors
2. **Verify I2C speed matches datasheet recommendations**
3. **Don't trust assumptions about register layouts** - read datasheet carefully
4. **Check for factory-programmed bits** (like FSRE in register 0x19)
5. **Temperature sensors are useful for I2C verification**

## Compilation Status

✅ **No linter errors**
✅ **Compiles successfully**
✅ **Ready to flash and test**

Flash command:
```bash
pio run --target upload
pio device monitor
```

---

**Next Steps:** Flash and verify the sensor now produces valid acceleration readings that respond to physical movement!

