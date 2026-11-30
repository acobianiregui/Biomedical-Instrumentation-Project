#pragma once
#include <Arduino.h>

class HX711Driver {
public:
    HX711Driver(uint8_t douPin, uint8_t sckPin);
    void begin();
    bool isReady();

    int32_t readRaw();
    
    void tare();
    void setCalibrationFactor(float factor);
    float getWeight();

    void startTare(unsigned samples = 20);
    void update();
    bool isTaring() const;

private:
    uint8_t douPin;
    uint8_t sckPin;
    float calibrationFactor;
    long offset;
    bool taring_ = false;
    unsigned tareSamples_ = 20;
    unsigned tareCount_ = 0;
    int64_t tareSum_ = 0;
};