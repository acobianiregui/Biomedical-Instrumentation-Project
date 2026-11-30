#include <Arduino.h>
#include "HX711Driver.h"

HX711Driver::HX711Driver(uint8_t douPin, uint8_t sckPin){
    this->douPin=douPin;
    this->sckPin=sckPin;
}

void HX711Driver::begin(){
    digitalWrite(sckPin, LOW);
    pinMode(douPin, INPUT);
    pinMode(sckPin, OUTPUT);
    calibrationFactor=1.0f;
    offset=0;
    delay(100);
}

bool HX711Driver::isReady(){
    return digitalRead(douPin)==LOW;
}

int32_t HX711Driver::readRaw(){

    while(!isReady()){
        delay(1);
    }

    uint32_t data = 0;

    // Prevent interruptions during communication
    static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&mux);

    delayMicroseconds(1);

    // Read 24 bits
    for(int i = 0; i < 24; i++){

        digitalWrite(sckPin, HIGH);
        delayMicroseconds(1);

        data = (data << 1) | digitalRead(douPin);

        digitalWrite(sckPin, LOW);
        delayMicroseconds(1);
    }

    // 25th pulse: Channel A, gain 128
    digitalWrite(sckPin, HIGH);
    delayMicroseconds(1);

    digitalWrite(sckPin, LOW);
    delayMicroseconds(1);

    portEXIT_CRITICAL(&mux);

    // Sign extension
    if(data & 0x800000){
        data |= 0xFF000000;
    }

    return (int32_t)data;
}


void HX711Driver::tare(){

    int64_t sum = 0;

    for(int i = 0; i < 20; i++){
        sum += readRaw();
    }

    offset = sum / 20;
}

void HX711Driver::setCalibrationFactor(float factor){
    calibrationFactor=factor;
}

float HX711Driver::getWeight(){
    int32_t raw=readRaw();
    return (raw-offset)/calibrationFactor;
}


void HX711Driver::startTare(unsigned samples) {
    if (samples == 0) return;

    tareSamples_ = samples;
    tareCount_ = 0;
    tareSum_ = 0;
    taring_ = true;
}

void HX711Driver::update() {
    if (!taring_ || !isReady()) {
        return;
    }

    tareSum_ += readRaw();
    tareCount_++;

    if (tareCount_ >= tareSamples_) {
        offset = tareSum_ / tareCount_;
        taring_ = false;
    }
}

bool HX711Driver::isTaring() const {
    return taring_;
}