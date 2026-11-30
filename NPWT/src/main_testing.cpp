#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "PinConfig.h"
#include "BluetoothManager.h"
#include "PIDController.h"
#include "BuzzerDriver.h"
#include "MoistureSensorDriver.h"
#include "PressureSensorDriver.h"
#include "PumpDriver.h"
#include "HX711Driver.h"
#include "ColorSensorDriver.h"
#include "ValveDriver.h"

// Existing driver objects
PIDController pid(-0.4f, -0.05f, -0.01f);
BluetoothManager bluetooth;
BuzzerDriver buzzer;
MoistureSensorDriver moistureSensor;
PressureSensorDriver pressure1(Wire, 0.0f, 1.0f, 0x28);
PressureSensorDriver pressure2(Wire1, 0.0f, 1.0f, 0x28);
PumpDriver pump;
HX711Driver hx711(Pins::HX711_DOUT, Pins::HX711_SCK);
ColorSensorDriver color(Wire1, 0x29);
ValveDriver valve(Pins::VALVE);

//COnfiguration
constexpr float target_pressure = -125.0f; // in mmHg
constexpr uint32_t ts = 100;               //in ms!!!!
constexpr int saturation_threshold = 80;  //in percentage
constexpr float replacement_threshold = 70.0f; // rovisional hysteresis
constexpr float pressure_tolerance = 6.25f; //5% of target
constexpr unsigned confirmation_samples = 3; // provisional filtering
constexpr float density = 1.0f; //IMPORTANT TO REPLACE WITH ACTUAL VALUE

//Calibration parameters for PID and purging
constexpr bool ENABLE_BENCH_ACTUATION = false; //only if other values checked
const float occlusion_threshold = 50; //in mmHg
const float vacuum_limit = 200;       //in mmHg aka max negative pressure that the tubing can support
const float positive_pressure_limit = 750; // to make sure it doesnt go out of the pressure sensor range
const float max_pump_speed = 100;      
constexpr uint32_t purge_duration = 0; 
constexpr uint32_t recovery_timeout = 0;
const float calibration_factor = NAN;  

//State and measurements
//REFER TO FLOWCHART TO UNDERSTAND
enum class SystemState { STARTUP, NORMAL, PURGING, VERIFY_PURGE, REPLACEMENT, FAULT };
SystemState state = SystemState::STARTUP;
struct SensorData {
    float p1 = NAN, p2 = NAN, diff = NAN, moisture = NAN;
    float weight = NAN, flow = NAN;
    uint8_t rgb[3] = {0, 0, 0};
    uint16_t clear = 0;
    String fluid = "UNKNOWN";
    bool pressureValid = false, colorValid = false;
} data;

uint32_t last_update = 0, last_good_pressure = 0;
float atmospheric_pressure1 = NAN, atmospheric_pressure2 = NAN;
bool pressure_initialized = false, color_initialized = false;
unsigned occlusion_samples = 0, recovery_samples = 0;
bool userReady = false, startRequested = false;
const char* fault_reason = "NONE";


float previousMass = NAN;
uint32_t previousMassTime = 0;

//////////////////////// MAIN FUNCTION HEADERS!!!!! //////////////////////////////
//To check implementation check bottom of the code
//Data aquisition and transformation
void acquireSensorData();
float estimateFlow(float previousMass, float currentMass, float deltaTime, float rho);
//Fault detection
bool settingsValid();
bool pressureWithinLimits();
bool targetReached();
bool detectOcclusion();
//Actuator control
void regulatePressure(float dt);
void stopActuators();
//State machine stuff
void enterFaultMode(const char* reason);
void enterPurgeMode();
void enterReplacementMode();
void resumeTherapy();
//Debugging
const char* stateName();
void transmitData();

///////////////////////////////////// SETUP FUNCTION////////////////////////////////////////////////

void setup() {
    pump.init(Pins::PUMP);
    pump.stopPump();
    valve.begin();
    buzzer.init(Pins::BUZZER);
    pid.reset();
    Serial.begin(115200);
    Wire.begin(Pins::I2C0_SDA, Pins::I2C0_SCL);
    Wire1.begin(Pins::I2C1_SDA, Pins::I2C1_SCL);
    bluetooth.begin();
    hx711.begin();
    hx711.setCalibrationFactor(calibration_factor);
    hx711.startTare();
    moistureSensor.init(Pins::MOISTURE, 620, 175);
    moistureSensor.setSaturationThreshold(saturation_threshold);
    const bool found1 = pressure1.begin();
    const bool found2 = pressure2.begin();
    //Gather reference point for pressure sensors
    const bool zero1 = found1 && pressure1.readPressureMmHg(atmospheric_pressure1);
    const bool zero2 = found2 && pressure2.readPressureMmHg(atmospheric_pressure2);
    pressure_initialized = zero1 && zero2 &&
        isfinite(atmospheric_pressure1) && isfinite(atmospheric_pressure2);
    color_initialized = color.begin();
    Serial.printf("P1: %s | P2: %s | Color: %s\n",
        found1 ? "YES" : "NO", found2 ? "YES" : "NO", color_initialized ? "YES" : "NO");
    Serial.println("Keep canister empty for automatic tare. Send s to start bench test, r after dressing replacement, x to stop.");
    if (!settingsValid()) Serial.println("Actuation locked: configure validated bench settings first.");
    last_update = millis();
}

void loop() {
    //Update function for drivers
    valve.update();
    buzzer.update();
    hx711.update();

    if (Serial.available()) {
        char cmd = Serial.read();
        if (cmd == 'x') enterFaultMode("Manual stop");
        if (cmd == 's' && state == SystemState::STARTUP) startRequested = true;
        if (cmd == 'r' && state == SystemState::REPLACEMENT) userReady = true;
    }

    uint32_t now = millis();
    if (now - last_update < ts) return; //If not sampling time, skip
    float dt = (now - last_update) / 1000.0f;
    last_update = now;

    //gather all info and store it in struct
    acquireSensorData();
    now = millis();

    //check presusre before controlling pump, if error switch to fault mode
    if (state != SystemState::STARTUP && state != SystemState::FAULT) {
        if (!pressureWithinLimits() || !isfinite(data.moisture)) {
            enterFaultMode("Pressure or moisture measurement outside limits");
        }
    }

    //satutration has higher priority
    if ((state == SystemState::NORMAL || state == SystemState::PURGING ||
         state == SystemState::VERIFY_PURGE) && moistureSensor.isSaturated()) {
        enterReplacementMode();
    }

    switch (state) {
        case SystemState::STARTUP:
            if (startRequested) {
                startRequested = false;
                if (!settingsValid() || !pressureWithinLimits() || !isfinite(data.moisture) || hx711.isTaring()) {
                    Serial.println("Start refused: check settings, sensors, and tare.");
                } else if (moistureSensor.isSaturated()) {
                    enterReplacementMode();
                } else {
                    resumeTherapy();
                }
            }
            break;

        case SystemState::NORMAL:
            if (detectOcclusion()) {
                enterPurgeMode();
            } else {
                if (targetReached()) last_good_pressure = now;
                if (now - last_good_pressure >= recovery_timeout) {
                    enterFaultMode("Unable to maintain target pressure");
                } else {
                    regulatePressure(dt);
                }
            }
            break;

        case SystemState::PURGING:
            //Activate valve to purge, then transition to verify_purge to check if this worked
            if (!valve.isOpen()) {
                pid.reset();
                recovery_samples = 0;
                last_good_pressure = now;
                state = SystemState::VERIFY_PURGE;
            }
            break;

        case SystemState::VERIFY_PURGE:
            //Reapply suction with the valve closed, allow for some tries else jump to error state
            if (now - last_good_pressure >= recovery_timeout) {
                enterFaultMode("Purge failed to restore pressure");
                break;
            }
            if (targetReached() && fabsf(data.diff) < occlusion_threshold &&
                pump.getPumpSpeed() > 0.0f) {
                ++recovery_samples;
            } else {
                recovery_samples = 0;
            }
            if (recovery_samples >= confirmation_samples) {
                resumeTherapy();
            } else {
                regulatePressure(dt);
            }
            break;

        case SystemState::REPLACEMENT:
            if (userReady) { //Manual reactivation cause the user should have time to change it themselves
                userReady = false; 
                if (data.moisture < replacement_threshold) resumeTherapy(); //resumeTherapy() transitions to normal state
                else Serial.println("Dressing still wet. Send r again when ready.");
            }
            break;

        case SystemState::FAULT:
            //REQUIRES USER INPUT TO RESET
            valve.close();
            pump.stopPump();
            break;
    }
    transmitData();
    valve.update();
    buzzer.update();
}

//////////////////////////////////////////// MAIN FILE FUNCTIONS /////////////////////////////////////////

void acquireSensorData() { //Function to collect all data and store it a struct (simpler main)
    float raw1 = NAN, raw2 = NAN;
    bool ok1 = pressure1.readPressureMmHg(raw1);
    valve.update();
    bool ok2 = pressure2.readPressureMmHg(raw2);
    valve.update();
    data.p1 = ok1 && pressure_initialized ? raw1 - atmospheric_pressure1 : NAN;
    data.p2 = ok2 && pressure_initialized ? raw2 - atmospheric_pressure2 : NAN;
    data.pressureValid = isfinite(data.p1) && isfinite(data.p2);
    data.diff = data.pressureValid ? data.p1 - data.p2 : NAN;
    data.moisture = moistureSensor.readMoisture();

    data.colorValid = color_initialized && color.readRGB(data.rgb, data.clear);
    valve.update();
    data.fluid = data.colorValid ? color.classifyColor(data.rgb, data.clear) : String("UNKNOWN");

    //estimate flow and mass
    data.weight = NAN;
    data.flow = NAN;

    if (!hx711.isTaring() && hx711.isReady() &&
        isfinite(calibration_factor) && calibration_factor != 0) {

        data.weight = hx711.getWeight();
        uint32_t now = millis();

        if (isfinite(previousMass) && now != previousMassTime) {
            data.flow = estimateFlow(previousMass,data.weight,(now - previousMassTime) / 1000.0f,density);
        }

        previousMass = data.weight;
        previousMassTime = now;
    }
}

float estimateFlow(float previousMass, float currentMass, float deltaTime, float rho) { //To compute flow based on the load cell measurement
    if (deltaTime <= 0 || rho <= 0) return NAN;
    return (currentMass - previousMass) / (rho * deltaTime); //  in ml/s
}

bool settingsValid() { //Ensure setting are ok to start working
    return ENABLE_BENCH_ACTUATION &&
        isfinite(occlusion_threshold) && occlusion_threshold > 0 &&
        isfinite(vacuum_limit) && vacuum_limit > -target_pressure + pressure_tolerance &&
        isfinite(positive_pressure_limit) && positive_pressure_limit > 0 &&
        isfinite(max_pump_speed) && max_pump_speed > 0 && max_pump_speed <= 100 &&
        purge_duration > 0 && recovery_timeout > 0 &&
        isfinite(calibration_factor) && calibration_factor != 0;
}

bool pressureWithinLimits() { //To make sure PID doesnt go wild
    return data.pressureValid &&
        data.p1 >= -vacuum_limit && data.p2 >= -vacuum_limit &&
        data.p1 <= positive_pressure_limit && data.p2 <= positive_pressure_limit;
}

bool targetReached() { 
    return fabsf(data.p1 - target_pressure) <= pressure_tolerance;
}

bool detectOcclusion() { //Since P2 is located at the pump, in case of an obstraction P2 should be more negative than P1
    if (pump.getPumpSpeed() > 0.0f && data.diff > occlusion_threshold) {
        if (occlusion_samples < confirmation_samples) ++occlusion_samples;
    } else {
        occlusion_samples = 0;
    }
    return occlusion_samples >= confirmation_samples;
}

void regulatePressure(float dt) {
    //error is negative because I coded it that way in the experiments, my bad gang
    float speed = pid.calculate_correction(target_pressure, data.p1, dt);
    if (!isfinite(speed)) {
        enterFaultMode("Invalid PID output");
        return;
    }
    pump.setPumpSpeed(constrain(speed, 0.0f, max_pump_speed));
}

void stopActuators() { //To make the loop function cleaner
    valve.close();
    pump.stopPump();
    pid.reset();
}

void enterFaultMode(const char* reason) { //if any problem arises, transition to FAULT state. Also give reason why
    stopActuators();
    userReady = false;
    fault_reason = reason;
    state = SystemState::FAULT; 
    buzzer.activateAlarm("high_pressure"); //idk i use this one for generic alarm 
    Serial.printf("FAULT: %s\n", reason);
}

void enterPurgeMode() { //If blockage deteted, transition to PURGE state
    stopActuators();
    buzzer.activateAlarm("low_pressure");
    state = SystemState::PURGING;
    valve.purge(purge_duration);
}

void enterReplacementMode() { //when dressing needs replacement, tranistion to that state
    stopActuators();
    userReady = false;
    buzzer.activateAlarm("SATURATION");
    state = SystemState::REPLACEMENT;
    Serial.println("Replace dressing and send r when ready.");
}

void resumeTherapy() { //after user confirms reactiviation, go back to normal state
    valve.close();
    pid.reset();
    buzzer.stopAlarm();
    occlusion_samples = 0;
    recovery_samples = 0;
    userReady = false;
    last_good_pressure = millis();
    state = SystemState::NORMAL;
}

//state machine name function
const char* stateName() {
    switch (state) {
        case SystemState::STARTUP: return "STARTUP";
        case SystemState::NORMAL: return "NORMAL";
        case SystemState::PURGING: return "PURGING";
        case SystemState::VERIFY_PURGE: return "VERIFY_PURGE";
        case SystemState::REPLACEMENT: return "REPLACEMENT";
        case SystemState::FAULT: return "FAULT";
    }
    return "UNKNOWN";
}

void transmitData() { //this function is just to make the transmission via bluetooth less bulky
    bluetooth.sendData(data.p1, data.p2, data.flow, data.moisture,
        data.colorValid ? float(data.rgb[0]) : NAN,
        data.colorValid ? float(data.rgb[1]) : NAN,
        data.colorValid ? float(data.rgb[2]) : NAN);
    Serial.printf("%s | P1=%.2f P2=%.2f dP=%.2f | Moisture=%.1f%% | Mass=%.2f g | Flow=%.3f mL/s | Fluid=%s | PWM=%.1f%% | Valve=%d | Fault=%s\n",
        stateName(), data.p1, data.p2, data.diff, data.moisture,
        data.weight, data.flow, data.fluid.c_str(), pump.getPumpSpeed(),
        int(valve.isOpen()), fault_reason);
}