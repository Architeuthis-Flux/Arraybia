/**
 * @file MultiDirectionalButton.h
 * @brief Multi-directional push switch reader via voltage divider ADC
 * 
 * Reads a 5-position switch (Press, Right, Down, Left, Up) wired as a single
 * voltage divider connected to an ADC pin. Each position produces a different
 * voltage level that is read as an ADC value.
 * 
 * ADC reading order (highest to lowest): Press, Right, Down, Left, Up
 */

#ifndef MULTI_DIRECTIONAL_BUTTON_H
#define MULTI_DIRECTIONAL_BUTTON_H

#include <Arduino.h>

// Button positions
enum ButtonPosition {
    BTN_NONE = 0,    // No button pressed
    BTN_PRESS,       // Center press (highest ADC)
    BTN_RIGHT,       // Right direction
    BTN_DOWN,        // Down direction
    BTN_LEFT,        // Left direction
    BTN_UP           // Up direction (lowest ADC)
};

class MultiDirectionalButton {
public:
    /**
     * @brief Constructor
     * @param pin ADC pin to read (e.g., PIN_PE2)
     * @param debounceMs Debounce time in milliseconds (default: 50ms)
     */
    MultiDirectionalButton(uint8_t pin, uint16_t debounceMs = 50);
    
    /**
     * @brief Initialize the button (sets up ADC)
     */
    void begin();
    
    /**
     * @brief Update the button state (call frequently in loop)
     * @return Current button position after debouncing
     */
    ButtonPosition update();
    
    /**
     * @brief Get the current stable button position
     * @return Current button position
     */
    ButtonPosition getPosition() const { return _currentPosition; }
    
    /**
     * @brief Check if button was just pressed (rising edge detection)
     * @param pos Button position to check
     * @return true if button position just became active
     */
    bool justPressed(ButtonPosition pos) const;
    
    /**
     * @brief Check if button was just released (falling edge detection)
     * @param pos Button position to check (or BTN_NONE for any release)
     * @return true if button was just released
     */
    bool justReleased() const;
    
    /**
     * @brief Get the raw ADC value (useful for calibration)
     * @return Current ADC reading (0-1023 for 10-bit ADC)
     */
    uint16_t getRawADC() const { return _lastADC; }
    
    /**
     * @brief Set custom ADC thresholds for each button position
     * @param press_min Minimum ADC for center press
     * @param right_min Minimum ADC for right
     * @param down_min Minimum ADC for down
     * @param left_min Minimum ADC for left
     * @param up_min Minimum ADC for up
     */
    void setThresholds(uint16_t press_min, uint16_t right_min, 
                      uint16_t down_min, uint16_t left_min, uint16_t up_min);
    
    /**
     * @brief Print current ADC reading and detected position (for debugging)
     */
    void printDebugInfo() const;

private:
    /**
     * @brief Read ADC and map to button position based on thresholds
     * @return Detected button position
     */
    ButtonPosition readPosition();
    
    // Pin configuration
    uint8_t _pin;
    
    // Debouncing
    uint16_t _debounceMs;
    unsigned long _lastChangeTime;
    ButtonPosition _rawPosition;
    ButtonPosition _currentPosition;
    ButtonPosition _lastPosition;
    
    // ADC value
    uint16_t _lastADC;
    
    // ADC thresholds (calibrated for typical voltage divider)
    // These are minimum values for each position
    // Order: highest to lowest ADC value
    uint16_t _threshold_press;   // ~900-1023 (closest to VCC)
    uint16_t _threshold_right;   // ~700-899
    uint16_t _threshold_down;    // ~500-699
    uint16_t _threshold_left;    // ~300-499
    uint16_t _threshold_up;      // ~100-299
    uint16_t _threshold_none;    // <100 (no button or floating)
};

#endif // MULTI_DIRECTIONAL_BUTTON_H



