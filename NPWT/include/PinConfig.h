#pragma once

#include <Arduino.h>

namespace Pins {
    // I2C Bus 0 (P1 and color sensor)
    constexpr uint8_t I2C0_SDA = 21;
    constexpr uint8_t I2C0_SCL = 22;

    // I2C Bus 1 (P2)
    constexpr uint8_t I2C1_SDA = 18;
    constexpr uint8_t I2C1_SCL = 19;

    // Moisture sensor
    constexpr uint8_t MOISTURE = 34;

    // Pump control
    constexpr uint8_t PUMP = 25;

    // Buzzer
    constexpr uint8_t BUZZER = 26;

    // HX711 pins
    constexpr uint8_t HX711_DOUT = 32;
    constexpr uint8_t HX711_SCK = 33;

    // Solenoid valve
    constexpr uint8_t VALVE = 27;

    // White LED
    constexpr uint8_t WHITE_LED = 23;
}