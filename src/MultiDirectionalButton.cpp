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
    , _center_press(768)   // Center value when PRESS is pressed
    , _center_right(682)   // Center value when RIGHT is pressed
    , _center_down(854)    // Center value when DOWN is pressed
    , _center_left(820)    // Center value when LEFT is pressed
    , _center_up(511)      // Center value when UP is pressed
    , _center_none(1023)   // Center value when no button pressed (idle high)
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

void MultiDirectionalButton::setCenterValues(uint16_t press_center, uint16_t right_center, 
                                            uint16_t down_center, uint16_t left_center, 
                                            uint16_t up_center, uint16_t none_center) {
    _center_press = press_center;
    _center_right = right_center;
    _center_down = down_center;
    _center_left = left_center;
    _center_up = up_center;
    _center_none = none_center;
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
    // Read ADC value (0-1023 for 10-bit ADC)
    _lastADC = analogRead(_pin);
    
    // Nearest-neighbor matching: find which center value is closest
    // Calculate absolute distance to each center point
    uint16_t dist_press = abs((int16_t)_lastADC - (int16_t)_center_press);
    uint16_t dist_right = abs((int16_t)_lastADC - (int16_t)_center_right);
    uint16_t dist_down = abs((int16_t)_lastADC - (int16_t)_center_down);
    uint16_t dist_left = abs((int16_t)_lastADC - (int16_t)_center_left);
    uint16_t dist_up = abs((int16_t)_lastADC - (int16_t)_center_up);
    uint16_t dist_none = abs((int16_t)_lastADC - (int16_t)_center_none);
    
    // Find minimum distance
    uint16_t min_dist = dist_press;
    ButtonPosition result = BTN_PRESS;
    
    if (dist_right < min_dist) {
        min_dist = dist_right;
        result = BTN_RIGHT;
    }
    if (dist_down < min_dist) {
        min_dist = dist_down;
        result = BTN_DOWN;
    }
    if (dist_left < min_dist) {
        min_dist = dist_left;
        result = BTN_LEFT;
    }
    if (dist_up < min_dist) {
        min_dist = dist_up;
        result = BTN_UP;
    }
    if (dist_none < min_dist) {
        min_dist = dist_none;
        result = BTN_NONE;
    }
    
    return result;
}



