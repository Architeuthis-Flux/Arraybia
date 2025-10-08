/**
 * @file MultiDirectionalButton.cpp
 * @brief Implementation of multi-directional push switch reader
 */

#include "MultiDirectionalButton.h"

MultiDirectionalButton::MultiDirectionalButton(uint8_t pin, uint16_t debounceMs)
    : _pin(pin)
    , _debounceMs(debounceMs)
    , _lastChangeTime(0)
    , _rawPosition(BTN_NONE)
    , _currentPosition(BTN_NONE)
    , _lastPosition(BTN_NONE)
    , _lastADC(0)
    , _threshold_press(900)   // Highest voltage (closest to VCC)
    , _threshold_right(700)
    , _threshold_down(500)
    , _threshold_left(300)
    , _threshold_up(100)      // Lowest voltage
    , _threshold_none(50)     // Below this = no button pressed
{
}

void MultiDirectionalButton::begin() {
    // Configure pin as analog input
    pinMode(_pin, INPUT);
    
    // Do an initial read to set baseline
    _lastADC = analogRead(_pin);
    _rawPosition = readPosition();
    _currentPosition = _rawPosition;
    _lastPosition = _currentPosition;
    _lastChangeTime = millis();
}

ButtonPosition MultiDirectionalButton::update() {
    // Read current position
    ButtonPosition newPosition = readPosition();
    
    unsigned long currentTime = millis();
    
    // Check if position has changed from raw reading
    if (newPosition != _rawPosition) {
        // Position changed, reset debounce timer
        _rawPosition = newPosition;
        _lastChangeTime = currentTime;
    }
    
    // Check if enough time has passed for debounce
    if ((currentTime - _lastChangeTime) >= _debounceMs) {
        // Position is stable, update current position if it changed
        if (_rawPosition != _currentPosition) {
            _lastPosition = _currentPosition;
            _currentPosition = _rawPosition;
        }
    }
    
    return _currentPosition;
}

bool MultiDirectionalButton::justPressed(ButtonPosition pos) const {
    return (_currentPosition == pos && _lastPosition != pos);
}

bool MultiDirectionalButton::justReleased() const {
    return (_currentPosition == BTN_NONE && _lastPosition != BTN_NONE);
}

void MultiDirectionalButton::setThresholds(uint16_t press_min, uint16_t right_min, 
                                          uint16_t down_min, uint16_t left_min, 
                                          uint16_t up_min) {
    _threshold_press = press_min;
    _threshold_right = right_min;
    _threshold_down = down_min;
    _threshold_left = left_min;
    _threshold_up = up_min;
}

void MultiDirectionalButton::printDebugInfo() const {
    Serial4.print("[BTN] ADC: ");
    Serial4.print(_lastADC);
    Serial4.print(" | Position: ");
    
    switch (_currentPosition) {
        case BTN_NONE:  Serial4.println("NONE"); break;
        case BTN_PRESS: Serial4.println("PRESS"); break;
        case BTN_RIGHT: Serial4.println("RIGHT"); break;
        case BTN_DOWN:  Serial4.println("DOWN"); break;
        case BTN_LEFT:  Serial4.println("LEFT"); break;
        case BTN_UP:    Serial4.println("UP"); break;
        default:        Serial4.println("UNKNOWN"); break;
    }
}

ButtonPosition MultiDirectionalButton::readPosition() {
    // Read ADC value (0-1023 for 10-bit ADC on AVR)
    _lastADC = analogRead(_pin);
    
    // Map ADC value to button position
    // Order from highest to lowest: Press, Right, Down, Left, Up
    
    if (_lastADC >= _threshold_press) {
        return BTN_PRESS;
    } else if (_lastADC >= _threshold_right) {
        return BTN_RIGHT;
    } else if (_lastADC >= _threshold_down) {
        return BTN_DOWN;
    } else if (_lastADC >= _threshold_left) {
        return BTN_LEFT;
    } else if (_lastADC >= _threshold_up) {
        return BTN_UP;
    } else {
        return BTN_NONE;
    }
}



