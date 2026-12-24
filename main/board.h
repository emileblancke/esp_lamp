// Adafruit MatrixPortal S3 pin map.
#pragma once

#include "driver/gpio.h"
#include "hub75.h"

namespace board {

constexpr gpio_num_t kButtonUp = GPIO_NUM_6;    // Grounded when pressed
constexpr gpio_num_t kButtonDown = GPIO_NUM_7;  // Grounded when pressed

inline Hub75Pins hub75_pins() {
    Hub75Pins pins{};
    pins.r1 = 42;
    pins.g1 = 41;
    pins.b1 = 40;
    pins.r2 = 38;
    pins.g2 = 39;
    pins.b2 = 37;
    pins.a = 45;
    pins.b = 36;
    pins.c = 48;
    pins.d = 35;
    pins.e = 21;  // Only reaches the panel through the address E solder jumper
    pins.lat = 47;
    pins.oe = 14;
    pins.clk = 2;
    return pins;
}

}  // namespace board
