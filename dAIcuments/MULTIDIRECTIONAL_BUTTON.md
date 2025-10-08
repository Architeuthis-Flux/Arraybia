# Multi-Directional Button Control

## Overview

A multi-directional push switch on pin **PE2** has been integrated to provide real-time control over the physics simulation parameters. The switch is wired as a voltage divider, producing different ADC values for each direction.

## Hardware Configuration

- **Pin**: PE2 (ADC input)
- **Switch Type**: 5-position multi-directional push switch
- **Wiring**: Single voltage divider circuit
- **ADC Range**: 0-1023 (10-bit ADC)

### ADC Thresholds (High to Low)

| Position | ADC Range | Threshold |
|----------|-----------|-----------|
| PRESS (Center) | 900-1023 | ≥900 |
| RIGHT | 700-899 | ≥700 |
| DOWN | 500-699 | ≥500 |
| LEFT | 300-499 | ≥300 |
| UP | 100-299 | ≥100 |
| NONE | 0-99 | <100 |

**Note**: These thresholds may need calibration based on your specific voltage divider resistor values. Use the `button.printDebugInfo()` function to view raw ADC readings.

## Button Controls

### UP Button
- **Function**: Increase gravity sensitivity
- **Effect**: Makes particles more responsive to tilting (accelerometer)
- **Range**: 0.01 - 0.5
- **Step**: 0.02
- **Visual Feedback**: Flash top 2 rows of LED matrix
- **Serial Output**: `[BTN] UP: Gravity↑ → ax=X.XXX ay=X.XXX`

### DOWN Button
- **Function**: Decrease gravity sensitivity
- **Effect**: Makes particles less responsive to tilting
- **Range**: 0.01 - 0.5
- **Step**: 0.02
- **Visual Feedback**: Flash bottom 2 rows of LED matrix
- **Serial Output**: `[BTN] DOWN: Gravity↓ → ax=X.XXX ay=X.XXX`

### RIGHT Button
- **Function**: Increase damping
- **Effect**: More viscous motion (slower, more resistance)
- **Range**: 0.5 - 0.99
- **Step**: 0.02
- **Visual Feedback**: Flash rows 7-8 of LED matrix
- **Serial Output**: `[BTN] RIGHT: Damping↑ (more viscous) → X.XXX`

### LEFT Button
- **Function**: Decrease damping
- **Effect**: More fluid motion (faster, less resistance)
- **Range**: 0.5 - 0.99
- **Step**: 0.02
- **Visual Feedback**: Flash rows 7-8 of LED matrix
- **Serial Output**: `[BTN] LEFT: Damping↓ (more fluid) → X.XXX`

### CENTER PRESS Button
- **Function**: Cycle through physics presets
- **Effect**: Loads one of 4 pre-configured physics profiles
- **Visual Feedback**: Flash rows 7-8 of LED matrix (longer duration)
- **Presets**:

#### Preset 1: BALANCED (Default)
- Accel Scale: 0.15
- Damping: 0.92
- Repulsion: 0.5
- Bounce: 0.6
- **Character**: Well-balanced, general purpose physics

#### Preset 2: FLOATY
- Accel Scale: 0.08
- Damping: 0.95
- Repulsion: 0.3
- Bounce: 0.8
- **Character**: Slow, graceful motion with gentle bounces

#### Preset 3: SNAPPY
- Accel Scale: 0.25
- Damping: 0.88
- Repulsion: 0.7
- Bounce: 0.5
- **Character**: Quick, responsive motion with tight control

#### Preset 4: CHAOTIC
- Accel Scale: 0.20
- Damping: 0.85
- Repulsion: 1.2
- Bounce: 0.7
- **Character**: Energetic, unpredictable motion with strong inter-particle forces

## Code Architecture

### Class: `MultiDirectionalButton`

Located in `src/MultiDirectionalButton.h` and `src/MultiDirectionalButton.cpp`

#### Key Features:
- **Debouncing**: 50ms default debounce time to prevent false triggers
- **Edge Detection**: `justPressed()` and `justReleased()` methods for one-shot actions
- **Calibration Support**: `setThresholds()` allows custom ADC threshold configuration
- **Debug Support**: `printDebugInfo()` shows raw ADC values and detected position

#### Main Methods:

```cpp
// Initialize the button
button.begin();

// Update button state (call in main loop)
ButtonPosition pos = button.update();

// Check for button press events
if (button.justPressed(BTN_UP)) {
    // Handle UP button press
}

// Get raw ADC value for calibration
uint16_t adc = button.getRawADC();

// Print debug information
button.printDebugInfo();
```

### Integration Points

1. **Pin Configuration** (line 64)
   ```cpp
   #define BUTTON_PIN PIN_PE2
   ```

2. **Global Object** (line 76)
   ```cpp
   MultiDirectionalButton button(BUTTON_PIN, 50);  // 50ms debounce
   ```

3. **Initialization** (setup(), line 220)
   ```cpp
   button.begin();
   ```

4. **Main Loop** (loop(), line 268)
   ```cpp
   processButtonInput();
   ```

5. **Parameter Processing** (processButtonInput(), line 1063)
   - Handles button press events
   - Updates physics parameters
   - Triggers visual feedback

6. **Visual Feedback** (flashParameterFeedback(), line 1191)
   - Briefly flashes LED rows/columns
   - Provides immediate tactile feedback

## Customization

### Adjusting ADC Thresholds

If your voltage divider produces different ADC values, calibrate the thresholds:

```cpp
// In setup(), after button.begin():
button.setThresholds(
    900,  // PRESS minimum
    700,  // RIGHT minimum
    500,  // DOWN minimum
    300,  // LEFT minimum
    100   // UP minimum
);
```

### Changing Step Sizes

Modify the constants in `processButtonInput()` (line 1068):

```cpp
const float ACCEL_STEP = 0.02f;    // Gravity sensitivity adjustment
const float DAMPING_STEP = 0.02f;   // Damping adjustment
const float MAG_STEP = 0.01f;       // Magnetic sensitivity adjustment
const float REPULSION_STEP = 0.1f;  // Repulsion strength adjustment
```

### Adding New Presets

Add more cases to the PRESS button handler (line 1134):

```cpp
case 4:  // Your custom preset
    settings.accel_x_scale = 0.30f;
    settings.accel_y_scale = 0.30f;
    settings.damping = 0.80f;
    settings.repulsion_strength = 0.8f;
    settings.bounce = 0.5f;
    Serial4.println("[BTN] PRESS: Preset 5 - CUSTOM");
    break;
```

Don't forget to update the modulo value:
```cpp
presetIndex = (presetIndex + 1) % 5;  // Now 5 presets
```

### Modifying Visual Feedback

The `flashParameterFeedback()` function can be enhanced:

```cpp
// Flash multiple rows in sequence
void flashParameterFeedback(int row, int duration) {
    if (row < 0 || row >= 16) return;
    
    // Create a pattern instead of solid line
    particleBuffer[row] = 0xAAAA;  // Alternating pattern
    // or
    particleBuffer[row] = 0x8001;  // Just corners
    // etc.
}
```

## Usage Tips

1. **Initial Testing**: Use the serial output to monitor button presses and parameter changes
2. **Calibration**: If button detection is unreliable, print raw ADC values with `button.printDebugInfo()`
3. **Parameter Tuning**: Start with a preset, then fine-tune with directional buttons
4. **Visual Feedback**: Watch the LED flashes to confirm button presses are registered
5. **Reset**: Cycle through presets to return to known good configurations

## Serial Commands

The button control works alongside existing serial commands:

```
show                      - Display current settings
set <param> <value>       - Set individual parameter
```

Example:
```
set ax_scale 0.20
set damping 0.85
show
```

## Technical Notes

### Debouncing
- Default 50ms debounce prevents mechanical switch bounce
- Adjustable via constructor parameter
- Uses timestamp-based debouncing for reliability

### Edge Detection
- `justPressed()` triggers once per button press (rising edge)
- `justReleased()` triggers once per button release (falling edge)
- Prevents continuous triggering while button is held

### Visual Feedback Timing
- Flash duration: 100-150ms
- Buffer save/restore prevents glitches
- Non-blocking (uses delay, but brief)

### ADC Reading
- Uses Arduino `analogRead()` function
- 10-bit resolution (0-1023)
- No external reference configuration needed

## Troubleshooting

### Button not responding
1. Check PE2 pin connection
2. Verify voltage divider wiring
3. Use `button.printDebugInfo()` to check ADC values
4. Adjust thresholds with `setThresholds()`

### Wrong button detected
1. Measure actual ADC values for each position
2. Recalibrate thresholds
3. Check for floating input when no button pressed

### Erratic behavior
1. Increase debounce time: `MultiDirectionalButton button(BUTTON_PIN, 100);`
2. Check for noise on ADC line
3. Add external filtering capacitor if needed

### No visual feedback
1. Verify LED matrix is functioning
2. Check that particles are visible
3. Adjust flash duration (increase from 100ms)

## Future Enhancements

Possible additions:
- Long-press detection for additional functions
- Button combinations (diagonal presses)
- Automatic parameter save to EEPROM
- Animated feedback patterns on LED matrix
- Context-sensitive button behavior based on current mode
- Haptic feedback (if hardware supports it)

## Summary

The multi-directional button provides an intuitive, real-time interface for adjusting physics simulation parameters without requiring a serial connection. The combination of directional controls (UP/DOWN for gravity, LEFT/RIGHT for damping) and preset cycling (CENTER PRESS) offers both fine-grained control and quick preset switching for different use cases.



