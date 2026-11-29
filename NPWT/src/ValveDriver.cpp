#include "ValveDriver.h"

ValveDriver:: ValveDriver(uint8_t pin):
    pin_(pin), active_(false), startTime_(0), duration_(0){}

void ValveDriver:: begin(){
    pinMode(pin_,OUTPUT);
    close();
}

void ValveDriver:: close(){
    digitalWrite(pin_,LOW);
    duration_=0;
    active_=false;
}

void ValveDriver::begin(){
    digitalWrite(pin_,HIGH);
    duration_=0;
    active_=true;
}

void ValveDriver::purge(uint32_t duration){ //in ms!!!!!
    if (active_ || duration==0){ //Not valid
        return;
    }
    open();
    startTime_=millis();
    duration_=duration;
}

void ValveDriver::update() {
    if (active_ && duration_ > 0) {
        if (millis() - startTime_ >= duration_) {
            close();
        }
    }
}

bool ValveDriver::isOpen() const {
    return active_;
}