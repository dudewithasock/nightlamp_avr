#pragma once
// Debug logging that compiles out completely in the release build.
//
// Enabled with -DNIGHTLAMP_DEBUG (env:debug). Output: Serial1 (USART1) TX on PA1 at 115200 8N1.
// PA1 is unused on the lamp. Serial1's default RX pin would be PA2 (our touch input), so the port is
// opened TX-only and PA2 is never claimed by the UART.
//
// Usage: DEBUG_INIT() once in setup(), DEBUG_LOG("hue=%u\n", hue) anywhere in hardware code,
// DEBUG_FLUSH() before power-down (the UART stops with the clock and would cut a byte in half).

#if defined(NIGHTLAMP_DEBUG)
#include <Arduino.h>
#define DEBUG_INIT()        Serial1.begin(115200, SERIAL_8N1 | SERIAL_TX_ONLY)
#define DEBUG_LOG(...)      Serial1.printf(__VA_ARGS__)
#define DEBUG_FLUSH()       Serial1.flush()
#else
#define DEBUG_INIT()        do { } while (0)
#define DEBUG_LOG(...)      do { } while (0)
#define DEBUG_FLUSH()       do { } while (0)
#endif
