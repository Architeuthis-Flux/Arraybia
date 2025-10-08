#ifndef LED_MATRIX_H
#define LED_MATRIX_H

#include <Arduino.h>

class LEDMatrix {
private:
    // Display buffer (16x16 = 256 bits = 16 unsigned ints)
    // VOLATILE: Modified by ISR
    volatile unsigned int displayBuffer[16];

    // Pin definitions (should match your hardware setup)
    unsigned char rowPins[16];
    unsigned char colPins[16];

    // Multiplexing state for non-blocking refresh
    // VOLATILE: Modified by ISR
    volatile unsigned char currentRow;

    // Character bitmap storage
    static const unsigned int charBitmaps[256][8]; // 8x8 character bitmaps

    // Graphics bitmap storage for common icons
    static const unsigned int iconBitmaps[][8];

    void clearBuffer();
    void drawBitmap(int x, int y, const unsigned int bitmap[8], int width, int height);
    void setPixel(int x, int y, bool state);
    bool getPixel(int x, int y);
    void setColumns(unsigned int b);
    
    // Timer setup functions
    void setupTimer();
    void startTimer();
    void stopTimer();

public:
    // Static instance pointer for ISR access
    static LEDMatrix* instance;
    
    // Timer interrupt control (public for ISR access)
    volatile bool timerEnabled;
    
    // Constructor
    LEDMatrix();

    // Setup function - call once in setup()
    void begin();
    
    // Enable/disable automatic refresh via timer interrupt
    void enableAutoRefresh();
    void disableAutoRefresh();

    // Basic display functions
    void clear();
    void show();              // Blocking: refreshes all 16 rows (takes ~16ms)
    void refreshRow();        // Non-blocking: refreshes only current row (fast!)
                              // NOTE: Called automatically by timer interrupt when auto-refresh enabled!

    // Text display functions
    void print(const char* text, int x = 0, int y = 0);
    void print(char character, int x = 0, int y = 0);
    void print(int number, int x = 0, int y = 0);
    void print(float number, int decimalPlaces, int x = 0, int y = 0);

    // Graphics functions
    void drawIcon(int iconIndex, int x, int y);

    // Status display functions for debugging
    void showStatus(const char* message);
    void showI2CStatus(bool device1Found, bool device2Found);

    // Advanced functions
    void setBrightness(int level); // If PWM is available
    void scrollText(const char* text, int delayMs = 100);

    // Direct buffer access for advanced users
    unsigned int* getBuffer();
    void setBuffer(unsigned int buffer[16]);
};

#endif // LED_MATRIX_H
