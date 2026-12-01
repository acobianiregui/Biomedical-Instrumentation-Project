#include "ColorSensorDriver.h"

#include <Arduino.h>
#include <Wire.h>

namespace {
    constexpr uint32_t OUTPUT_MIN_COUNTS = 1677722UL;
    constexpr uint32_t OUTPUT_MAX_COUNTS = 15099494UL;
    constexpr uint8_t COMMAND[] = {0xB4};
    constexpr uint8_t STATUS_BUSY = 0x20;
    constexpr uint8_t STATUS_MEMORY_ERROR = 0x04;
    constexpr uint8_t STATUS_MATH_SATURATION = 0x01;
}

ColorSensorDriver::ColorSensorDriver(TwoWire& bus, uint8_t address)
    : bus_(bus), address_(address) {
}

bool ColorSensorDriver::begin() {
    // Power on
    bus_.beginTransmission(address_);
    bus_.write(0x80);
    bus_.write(0x01);

    if (bus_.endTransmission() != 0)
        return false;

    delay(3);

    // Integration time: 24 ms
    bus_.beginTransmission(address_);
    bus_.write(0x81);
    bus_.write(0xF6);

    if (bus_.endTransmission() != 0)
        return false;

    // Enable RGBC measurements
    bus_.beginTransmission(address_);
    bus_.write(0x80);
    bus_.write(0x03);

    if (bus_.endTransmission() != 0)
        return false;

    delay(30);

    return true;
}

bool ColorSensorDriver :: readRGB(uint8_t (&rgb)[3],uint16_t& c){
    //The color sensor uses 16 bit for each color, but we'll store it with 8 bit (0-255) range
    uint16_t reading[4]={0,0,0,0};
    uint8_t buf[8]={0};
    bus_.beginTransmission(address_);
    if (bus_.write(COMMAND, sizeof(COMMAND)) != sizeof(COMMAND)) {
        Serial.println("ERROR: Could not write command");
        bus_.endTransmission();
        return false;
    }
    if (bus_.endTransmission() != 0) {

        return false;
    }
    if (bus_.requestFrom(address_, (uint8_t)8) != 8) {
        Serial.println("ERROR: Incomplete sensor reading");
        return false;
    }
    //At least 5ms delay
    delay(10);

    for (uint8_t i = 0; i < 8; i++) {
        buf[i] = bus_.read();
    }

    // Reconstruct 16-bit values
    for (uint8_t i = 0; i < 4; i++) {
        reading[i] = (uint16_t)buf[2*i] |
                    ((uint16_t)buf[2*i+1] << 8);
    }
    if (reading[0]>0){ //This is c
        c=reading[0];
        rgb[0]=(uint8_t)min(255.0f, ((float) reading[1]/ (float) c) * 255.0f); //This is red
        rgb[1]=(uint8_t)min(255.0f, ((float) reading[2]/ (float) c) * 255.0f); //This is green
        rgb[2]=(uint8_t)min(255.0f, ((float) reading[3]/ (float) c) * 255.0f); //This is blue
    }else{
        return false;
    }

    return true;
}
String ColorSensorDriver::classifyColor(
    const uint8_t (&rgb)[3], uint16_t c) {

    float r = rgb[0];
    float g = rgb[1];
    float b = rgb[2];

    // Insufficient illumination
    if (c < 50) {
        return "UNKNOWN";
    }

    // Red (including pink)
    if (r >= 1.10f * g &&
        r >= 1.25f * b &&
        g <= 1.30f * b) {
        return "CLEAR_RED";
    }

    // Green
    if (g > 1.30f * r &&
        g > 1.30f * b) {
        return "CLEAR_GREEN";
    }

    // Yellow
    if (r >= 1.50f * b &&
        g >= 1.50f * b &&
        r <= 1.30f * g &&
        g <= 1.30f * r) {
        return "CLEAR_YELLOW";
    }

    // Brown (regardless of opacity)
    if (r > 1.30f * g &&
        g > 1.30f * b) {
        return "BROWN";
    }

    return "UNKNOWN";
}