#pragma once

#include <Arduino.h>

class ValveDriver{
    public:
        ValveDriver(uint8_t pin);
        void begin();

        void open();
        void close();

        void purge(uint32_t duration);
        void update();
        bool isOpen() const; //Const is to avoid modifying active_

    private:
        uint8_t pin_;
        bool active_;
        uint32_t startTime_;
        uint32_t duration_;
};