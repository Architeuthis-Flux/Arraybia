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
     * @brief Set center ADC values for each button position (for nearest-neighbor matching)
     * @param press_center Center ADC value when PRESS is pressed
     * @param right_center Center ADC value when RIGHT is pressed
     * @param down_center Center ADC value when DOWN is pressed
     * @param left_center Center ADC value when LEFT is pressed
     * @param up_center Center ADC value when UP is pressed
     * @param none_center Center ADC value when no button is pressed (optional, default 1023)
     */
    void setCenterValues(uint16_t press_center, uint16_t right_center, 
                        uint16_t down_center, uint16_t left_center, 
                        uint16_t up_center, uint16_t none_center = 1023);
    
    /**
     * @brief Print current ADC reading and detected position (for debugging)
     */
    void printDebugInfo() const;
    
    /**
     * @brief Get center values (for debugging)
     */
    uint16_t getCenterPress() const { return _center_press; }
    uint16_t getCenterRight() const { return _center_right; }
    uint16_t getCenterDown() const { return _center_down; }
    uint16_t getCenterLeft() const { return _center_left; }
    uint16_t getCenterUp() const { return _center_up; }
    uint16_t getCenterNone() const { return _center_none; }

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
    
    // ADC center values for each button position (nearest-neighbor matching)
    // The button position is determined by finding which center is closest to current ADC
    uint16_t _center_press;   // Center value when PRESS button is pressed
    uint16_t _center_right;   // Center value when RIGHT button is pressed
    uint16_t _center_down;    // Center value when DOWN button is pressed
    uint16_t _center_left;    // Center value when LEFT button is pressed
    uint16_t _center_up;      // Center value when UP button is pressed
    uint16_t _center_none;    // Center value when no button is pressed (idle state)
};

#endif // MULTI_DIRECTIONAL_BUTTON_H



