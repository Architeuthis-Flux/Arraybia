#include "LEDMatrix.h"
#include <string.h>  // For memcpy, strlen

// ========== Static Instance Pointer for ISR ==========
LEDMatrix* LEDMatrix::instance = nullptr;

// ========== Timer Interrupt Service Routine ==========
// TCB0 overflow interrupt - called at ~1kHz to refresh one row of the display
ISR(TCB0_INT_vect) {
    // Clear interrupt flag
    TCB0.INTFLAGS = TCB_CAPT_bm;
    
    // Call refreshRow if instance exists and timer is enabled
    if (LEDMatrix::instance != nullptr && LEDMatrix::instance->timerEnabled) {
        LEDMatrix::instance->refreshRow();
    }
}

// Character bitmaps for ASCII characters (8x8 pixels)
// This is a basic set - could be expanded for more characters
const unsigned int LEDMatrix::charBitmaps[256][8] = {
    // Initialize all to 0 first, then set specific characters
    {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0},
    {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0},

    // Space
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // ' '

    // Basic characters
    {0b00011000, 0b00011000, 0b00011000, 0b00011000, 0b00000000, 0b00011000, 0b00000000, 0b00000000}, // '!'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '"'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '#'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '$'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '%'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '&'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '''

    {0b00000000, 0b00000000, 0b00011100, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '('
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // ')'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '*'
    {0b00000000, 0b00011000, 0b00011000, 0b01111110, 0b00011000, 0b00011000, 0b00000000, 0b00000000}, // '+'

    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00011000, 0b00011000, 0b00010000, 0b00000000}, // ','
    {0b00000000, 0b00000000, 0b00011100, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '-'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00011000, 0b00011000, 0b00000000}, // '.'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '/'

    // Numbers
    {0b00111100, 0b01000110, 0b01001010, 0b01010010, 0b01100010, 0b00111100, 0b00000000, 0b00000000}, // '0'
    {0b00011000, 0b00111000, 0b00011000, 0b00011000, 0b00011000, 0b01111110, 0b00000000, 0b00000000}, // '1'
    {0b00111100, 0b01000010, 0b00000010, 0b00111100, 0b01100000, 0b01111110, 0b00000000, 0b00000000}, // '2'
    {0b00111100, 0b01000010, 0b00001100, 0b00000010, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // '3'
    {0b00001100, 0b00010100, 0b00100100, 0b01000100, 0b01111110, 0b00000100, 0b00000000, 0b00000000}, // '4'
    {0b01111110, 0b01000000, 0b01111100, 0b00000010, 0b00000010, 0b01111100, 0b00000000, 0b00000000}, // '5'
    {0b00111100, 0b01000000, 0b01111100, 0b01000010, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // '6'
    {0b01111110, 0b00000010, 0b00000100, 0b00001000, 0b00010000, 0b00010000, 0b00000000, 0b00000000}, // '7'
    {0b00111100, 0b01000010, 0b00111100, 0b01000010, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // '8'
    {0b00111100, 0b01000010, 0b01000010, 0b00111110, 0b00000010, 0b00111100, 0b00000000, 0b00000000}, // '9'

    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // ':'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // ';'
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '<'
    {0b00000000, 0b00000000, 0b01111100, 0b00000000, 0b01111100, 0b00000000, 0b00000000, 0b00000000}, // '='
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000}, // '>'
    {0b00111100, 0b01000010, 0b00000100, 0b00001000, 0b00010000, 0b00000000, 0b00010000, 0b00000000}, // '?'

    // Uppercase letters A-Z (offset by 'A' - ' ')
    {0b00111100, 0b01000010, 0b01000010, 0b01111110, 0b01000010, 0b01000010, 0b00000000, 0b00000000}, // 'A'
    {0b01111100, 0b01000010, 0b01111100, 0b01000010, 0b01000010, 0b01111100, 0b00000000, 0b00000000}, // 'B'
    {0b00111100, 0b01000010, 0b01000000, 0b01000000, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // 'C'
    {0b01111100, 0b01000010, 0b01000010, 0b01000010, 0b01000010, 0b01111100, 0b00000000, 0b00000000}, // 'D'
    {0b01111110, 0b01000000, 0b01111100, 0b01000000, 0b01000000, 0b01111110, 0b00000000, 0b00000000}, // 'E'
    {0b01111110, 0b01000000, 0b01111100, 0b01000000, 0b01000000, 0b01000000, 0b00000000, 0b00000000}, // 'F'
    {0b00111100, 0b01000010, 0b01000000, 0b01001110, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // 'G'
    {0b01000010, 0b01000010, 0b01111110, 0b01000010, 0b01000010, 0b01000010, 0b00000000, 0b00000000}, // 'H'
    {0b00111100, 0b00011000, 0b00011000, 0b00011000, 0b00011000, 0b00111100, 0b00000000, 0b00000000}, // 'I'
    {0b00011110, 0b00001000, 0b00001000, 0b00001000, 0b01001000, 0b00110000, 0b00000000, 0b00000000}, // 'J'
    {0b01000010, 0b01000100, 0b01011000, 0b01100000, 0b01011000, 0b01000100, 0b00000000, 0b00000000}, // 'K'
    {0b01000000, 0b01000000, 0b01000000, 0b01000000, 0b01000000, 0b01111110, 0b00000000, 0b00000000}, // 'L'
    {0b01000010, 0b01100110, 0b01011010, 0b01000010, 0b01000010, 0b01000010, 0b00000000, 0b00000000}, // 'M'
    {0b01000010, 0b01100010, 0b01010010, 0b01001010, 0b01000110, 0b01000010, 0b00000000, 0b00000000}, // 'N'
    {0b00111100, 0b01000010, 0b01000010, 0b01000010, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // 'O'
    {0b01111100, 0b01000010, 0b01111100, 0b01000000, 0b01000000, 0b01000000, 0b00000000, 0b00000000}, // 'P'
    {0b00111100, 0b01000010, 0b01000010, 0b01001010, 0b01000100, 0b00111010, 0b00000000, 0b00000000}, // 'Q'
    {0b01111100, 0b01000010, 0b01111100, 0b01011000, 0b01000100, 0b01000010, 0b00000000, 0b00000000}, // 'R'
    {0b00111100, 0b01000000, 0b00111100, 0b00000010, 0b00000010, 0b01111100, 0b00000000, 0b00000000}, // 'S'
    {0b01111110, 0b00011000, 0b00011000, 0b00011000, 0b00011000, 0b00011000, 0b00000000, 0b00000000}, // 'T'
    {0b01000010, 0b01000010, 0b01000010, 0b01000010, 0b01000010, 0b00111100, 0b00000000, 0b00000000}, // 'U'
    {0b01000010, 0b01000010, 0b01000010, 0b01000010, 0b00100100, 0b00011000, 0b00000000, 0b00000000}, // 'V'
    {0b01000010, 0b01000010, 0b01000010, 0b01011010, 0b01100110, 0b01000010, 0b00000000, 0b00000000}, // 'W'
    {0b01000010, 0b00100100, 0b00011000, 0b00011000, 0b00100100, 0b01000010, 0b00000000, 0b00000000}, // 'X'
    {0b01000010, 0b00100100, 0b00011000, 0b00011000, 0b00011000, 0b00011000, 0b00000000, 0b00000000}, // 'Y'
    {0b01111110, 0b00000010, 0b00011100, 0b00110000, 0b01100000, 0b01111110, 0b00000000, 0b00000000}, // 'Z'
};

// Icon bitmaps for common debugging symbols
const unsigned int LEDMatrix::iconBitmaps[][8] = {
    // Check mark (found/good)
    {0b00000000, 0b00000001, 0b00000010, 0b01000100, 0b00101000, 0b00010000, 0b00000000, 0b00000000},

    // X mark (not found/error)
    {0b01000010, 0b00100100, 0b00011000, 0b00011000, 0b00100100, 0b01000010, 0b00000000, 0b00000000},

    // Warning triangle
    {0b00011000, 0b00111100, 0b01111110, 0b00011000, 0b00011000, 0b00011000, 0b00000000, 0b00000000},

    // Info icon (circle-like)
    {0b00111100, 0b01000010, 0b01011010, 0b01011010, 0b01000010, 0b00111100, 0b00000000, 0b00000000},

    // Heart (for testing)
    {0b00100100, 0b01011010, 0b01111110, 0b01111110, 0b00111100, 0b00011000, 0b00000000, 0b00000000},
};

// Constructor
LEDMatrix::LEDMatrix() {
    // Initialize pin arrays with your hardware pin definitions
    // These should match the definitions in your main file
    unsigned char tempRows[] = {PIN_PD0,  PIN_PD1,  PIN_PD2,  PIN_PD3,  PIN_PD4,  PIN_PD5,
                                PIN_PD6,  PIN_PD7,  PIN_PF0,  PIN_PF1,  PIN_PF2,  PIN_PF3,
                                PIN_PF4,  PIN_PF5,  PIN_PB4,  PIN_PB5};
    unsigned char tempCols[] = {PIN_PA0,  PIN_PA1,  PIN_PA2,  PIN_PA3,  PIN_PA4,  PIN_PA5,
                                PIN_PA6,  PIN_PA7,  PIN_PB0,  PIN_PB1,  PIN_PB2,  PIN_PB3,
                                PIN_PC4,  PIN_PC5,  PIN_PC6,  PIN_PC7};

    memcpy(rowPins, tempRows, sizeof(tempRows));
    memcpy(colPins, tempCols, sizeof(tempCols));

    currentRow = 0;  // Start at first row
    timerEnabled = false;  // Timer starts disabled
    clearBuffer();
    
    // Set static instance pointer for ISR access
    instance = this;
}

// Setup function
void LEDMatrix::begin() {
    // Set all row and column pins as outputs
    for (int i = 0; i < 16; i++) {
        pinMode(rowPins[i], OUTPUT);
        pinMode(colPins[i], OUTPUT);

        // Set initial state (rows LOW = off, columns HIGH = off for active-low columns)
        digitalWrite(rowPins[i], LOW);
        digitalWrite(colPins[i], HIGH);
    }
    
    // Setup and start the timer for automatic refresh
    setupTimer();
}

// Clear the display buffer
void LEDMatrix::clearBuffer() {
    for (int i = 0; i < 16; i++) {
        displayBuffer[i] = 0;
    }
}

// Clear the display
void LEDMatrix::clear() {
    clearBuffer();
    show();
}

// Show the current buffer on the LED matrix (BLOCKING - takes ~16ms)
void LEDMatrix::show() {
    // Turn on each row in series
    for (unsigned char i = 0; i < 16; i++) {
        setColumns(displayBuffer[i]); // Set columns for this specific row

        digitalWrite(rowPins[i], HIGH); // Turn on row (active-HIGH)
        delayMicroseconds(1000); // Adjust timing as needed
        digitalWrite(rowPins[i], LOW);  // Turn off row
    }
}

// Refresh only the current row (NON-BLOCKING - very fast!)
// Call this repeatedly in your main loop for smooth multiplexing
void LEDMatrix::refreshRow() {
    // CRITICAL: Turn off current row FIRST to prevent ghosting
    // Row active-HIGH (inverted from previous assumption)
    digitalWrite(rowPins[currentRow], LOW);
    
    // Move to next row (wrap around at 16)
    currentRow++;
    if (currentRow >= 16) {
        currentRow = 0;
    }
    
    // Set columns for the NEW current row
    setColumns(displayBuffer[currentRow]);
    
    // Turn on the NEW current row (active-HIGH)
    digitalWrite(rowPins[currentRow], HIGH);
}

// Set column states for a row
// Columns are active-LOW: LOW = LED ON, HIGH = LED OFF (when row is active)
void LEDMatrix::setColumns(unsigned int b) {
    // Use the pin arrays defined in the constructor
    // Keep ~b inversion - columns are active-LOW for this matrix
    digitalWrite(colPins[0], (~b >> 0) & 0x01);   // COL_1
    digitalWrite(colPins[1], (~b >> 1) & 0x01);   // COL_2
    digitalWrite(colPins[2], (~b >> 2) & 0x01);   // COL_3
    digitalWrite(colPins[3], (~b >> 3) & 0x01);   // COL_4
    digitalWrite(colPins[4], (~b >> 4) & 0x01);   // COL_5
    digitalWrite(colPins[5], (~b >> 5) & 0x01);   // COL_6
    digitalWrite(colPins[6], (~b >> 6) & 0x01);   // COL_7
    digitalWrite(colPins[7], (~b >> 7) & 0x01);   // COL_8
    digitalWrite(colPins[8], (~b >> 8) & 0x01);   // COL_9
    digitalWrite(colPins[9], (~b >> 9) & 0x01);   // COL_10
    digitalWrite(colPins[10], (~b >> 10) & 0x01); // COL_11
    digitalWrite(colPins[11], (~b >> 11) & 0x01); // COL_12
    digitalWrite(colPins[12], (~b >> 12) & 0x01); // COL_13
    digitalWrite(colPins[13], (~b >> 13) & 0x01); // COL_14
    digitalWrite(colPins[14], (~b >> 14) & 0x01); // COL_15
    digitalWrite(colPins[15], (~b >> 15) & 0x01); // COL_16
}

// Draw a bitmap at position (x, y)
void LEDMatrix::drawBitmap(int x, int y, const unsigned int bitmap[8], int width, int height) {
    for (int row = 0; row < height && (y + row) < 16; row++) {
        for (int col = 0; col < width && (x + col) < 16; col++) {
            if (bitmap[row] & (1 << (15 - col))) { // Check if bit is set (note: MSB first)
                setPixel(x + col, y + row, true);
            }
        }
    }
}

// Set a single pixel
void LEDMatrix::setPixel(int x, int y, bool state) {
    if (x >= 0 && x < 16 && y >= 0 && y < 16) {
        unsigned int mask = 1 << (15 - x); // Convert x coordinate to bit position
        if (state) {
            displayBuffer[y] |= mask;
        } else {
            displayBuffer[y] &= ~mask;
        }
    }
}

// Get a single pixel state
bool LEDMatrix::getPixel(int x, int y) {
    if (x >= 0 && x < 16 && y >= 0 && y < 16) {
        unsigned int mask = 1 << (15 - x);
        return (displayBuffer[y] & mask) != 0;
    }
    return false;
}

// Print a string at position (x, y)
void LEDMatrix::print(const char* text, int x, int y) {
    int currentX = x;
    for (int i = 0; text[i] != '\0' && currentX < 16; i++) {
        char c = text[i];
        if (c >= ' ' && c <= 'Z') { // Only handle printable ASCII for now
            drawBitmap(currentX, y, charBitmaps[c - ' '], 8, 8);
            currentX += 8; // Move to next character position
        }
    }
}

// Print a single character
void LEDMatrix::print(char character, int x, int y) {
    if (character >= ' ' && character <= 'Z') {
        drawBitmap(x, y, charBitmaps[character - ' '], 8, 8);
    }
}

// Print an integer number
void LEDMatrix::print(int number, int x, int y) {
    char buffer[8];
    itoa(number, buffer, 10);
    print(buffer, x, y);
}

// Print a floating point number with specified decimal places
void LEDMatrix::print(float number, int decimalPlaces, int x, int y) {
    char buffer[16];
    dtostrf(number, 8, decimalPlaces, buffer);
    print(buffer, x, y);
}

// Draw an icon at position (x, y)
void LEDMatrix::drawIcon(int iconIndex, int x, int y) {
    if (iconIndex >= 0 && iconIndex < 5) { // We defined 5 icons
        drawBitmap(x, y, iconBitmaps[iconIndex], 8, 8);
    }
}

// Show status message
void LEDMatrix::showStatus(const char* message) {
    clear();
    print(message, 0, 4); // Center vertically
    show();
}

// Show I2C device status
void LEDMatrix::showI2CStatus(bool device1Found, bool device2Found) {
    clear();

    // Show "ACCEL" for accelerometer
    print("ACCEL", 0, 0);
    drawIcon(device1Found ? 0 : 1, 0, 8); // Check mark or X

    // Show "MAG" for magnetometer
    print("MAG", 8, 0);
    drawIcon(device2Found ? 0 : 1, 8, 8); // Check mark or X

    show();
}

// Set brightness (if PWM is available on your setup)
void LEDMatrix::setBrightness(int level) {
    // This would need PWM-capable pins or could adjust delay timing
    // For now, just a placeholder
}

// Scroll text across the display
void LEDMatrix::scrollText(const char* text, int delayMs) {
    int textLength = strlen(text) * 8; // Each character is 8 pixels wide
    for (int offset = 16; offset >= -textLength; offset--) {
        clear();
        print(text, offset, 4);
        show();
        delay(delayMs);
    }
}

// Get buffer for direct access
unsigned int* LEDMatrix::getBuffer() {
    return (unsigned int*)displayBuffer;
}

// Set buffer directly
void LEDMatrix::setBuffer(unsigned int buffer[16]) {
    // Temporarily disable interrupts for atomic buffer update
    uint8_t oldSREG = SREG;
    cli();
    memcpy((void*)displayBuffer, buffer, sizeof(displayBuffer));
    SREG = oldSREG;
}

// ========== Timer Configuration ==========
// Setup TCB0 timer for 1kHz refresh rate (refresh one row every 1ms)
// With 16 rows, this gives us 62.5Hz full display refresh rate
void LEDMatrix::setupTimer() {
    // Disable timer while configuring
    TCB0.CTRLA = 0;
    
    // Calculate timer period for 1kHz interrupt rate
    // F_CPU = 24MHz (typical for AVR128DB48)
    // We want 1kHz = 1ms period
    // With CLK_PER prescaler = 2:
    // Timer ticks at F_CPU/2 = 12MHz
    // For 1ms period: 12MHz / 1000Hz = 12000 ticks
    // For 2ms period (slower, more stable): 12MHz / 500Hz = 24000 ticks
    // For 0.5ms period (faster, brighter): 12MHz / 2000Hz = 6000 ticks
    
    // Use PERIODIC interrupt mode
    TCB0.CTRLB = TCB_CNTMODE_INT_gc;  // Periodic interrupt mode
    
    // Set compare value for 1kHz (1ms period)
    // Adjust this value to tune refresh rate:
    // - Lower value = faster refresh = brighter display but more CPU time
    // - Higher value = slower refresh = dimmer display but less CPU time
    TCB0.CCMP = 12000;  // 1kHz with DIV2 prescaler at 24MHz
    
    // Enable interrupt
    TCB0.INTCTRL = TCB_CAPT_bm;  // Enable capture/compare interrupt
    
    // Start timer with DIV2 prescaler
    TCB0.CTRLA = TCB_ENABLE_bm | TCB_CLKSEL_DIV2_gc;
    
    // Enable timer by default
    timerEnabled = true;
}

// Start the timer interrupt
void LEDMatrix::startTimer() {
    timerEnabled = true;
    TCB0.CTRLA |= TCB_ENABLE_bm;
}

// Stop the timer interrupt
void LEDMatrix::stopTimer() {
    timerEnabled = false;
    TCB0.CTRLA &= ~TCB_ENABLE_bm;
}

// Enable automatic refresh (public interface)
void LEDMatrix::enableAutoRefresh() {
    startTimer();
}

// Disable automatic refresh (public interface)
void LEDMatrix::disableAutoRefresh() {
    stopTimer();
}
