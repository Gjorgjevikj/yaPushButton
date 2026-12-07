// Minimal Arduino API mock for host-side unit tests of yaPushButton.
// Time and the pin level are simulated: tests set mock_millis and mock_pin_level.
#ifndef MOCK_ARDUINO_H
#define MOCK_ARDUINO_H

#include <stdint.h>
#include <stddef.h>

typedef uint8_t byte;

#define LOW 0
#define HIGH 1
#define INPUT 0
#define INPUT_PULLUP 2

extern unsigned long mock_millis;  // the value millis() returns
extern int mock_pin_level;         // the value digitalRead() returns (for any pin)
extern int mock_pin_mode;          // the last mode passed to pinMode()

inline unsigned long millis() { return mock_millis; }
inline int digitalRead(uint8_t) { return mock_pin_level; }
inline void pinMode(uint8_t, uint8_t mode) { mock_pin_mode = mode; }

#endif
