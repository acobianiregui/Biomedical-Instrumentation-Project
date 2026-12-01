#include "MoistureSensorDriver.h"
#include <Arduino.h>

void MoistureSensorDriver::init(int pin, int dry, int wet) {
    moisturePin = pin;
    dryValue = dry;
    wetValue = wet;

    pinMode(moisturePin, INPUT);
    analogReadResolution(10);//0-1023
}

void MoistureSensorDriver::setSaturationThreshold(int threshold) {
    saturationThreshold = constrain(threshold, 0, 100);
}

bool MoistureSensorDriver::isSaturated() {
    return currentMoisture >= saturationThreshold;
}

float MoistureSensorDriver::readMoisture() {

    float rawValue = 0.0f;

    //take avg of 20 measurements
    for (int i = 0; i < 20; i++) {
        rawValue += analogRead(moisturePin);
    }

    rawValue /= 20.0f;

    if (wetValue == dryValue) {
        currentMoisture = NAN;
        return currentMoisture;
    }

    currentMoisture = 100.0f * (rawValue - dryValue) / (wetValue - dryValue);

    currentMoisture = constrain(currentMoisture, 0.0f, 100.0f);

    return currentMoisture;
}
