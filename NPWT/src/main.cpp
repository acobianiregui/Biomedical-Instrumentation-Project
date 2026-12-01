#include <Arduino.h>
#include <Wire.h>
#include "HX711.h"
//Pin configuration
#include "PinConfig.h"
//Include drivers made for the project
#include "BluetoothManager.h"
#include "PIDController.h"
#include "BuzzerDriver.h"
#include "MoistureSensorDriver.h"
#include "PressureSensorDriver.h"
#include "PumpDriver.h"
#include "HX711Driver.h"
#include "ColorSensorDriver.h"
#include "ValveDriver.h"

//////////////////// DECLARE OBJECTS HERE ! //////////////////////////////////////////
//PIDController object with params
PIDController pid(-0.4f,-0.05f,-0.01f); //change based on trials
//Bluetooth manager class
BluetoothManager bluetooth;
BuzzerDriver buzzer;
MoistureSensorDriver moistureSensor;
PressureSensorDriver pressure1(Wire, 0.0f, 1.0f, 0x28); 
PressureSensorDriver pressure2(Wire1, 0.0f, 1.0f, 0x28);
PumpDriver pump;
ColorSensorDriver color(Wire1,0x29);
ValveDriver valve(Pins::VALVE);
HX711Driver hx711(Pins::HX711_DOUT,Pins::HX711_SCK);

 
///////////Set global variables///////////////////////////////////////////////////
float target_pressure= -125.0f; //differential pressure desired
unsigned long last_update=0;  //to keep track of time
uint16_t ts=100; //sampling period, in milliseconds
float atmospheric_pressure;
float pump_speed=0.0f;

void setup() {
  //Setup configurations (see PinConfig.h for clarification)
  Serial.begin(115200); //Set bit rate for transmission
  bluetooth.begin();
  delay(5000);
  //Initialize I2C BEFORE probing sensors.
  Wire.begin(Pins::I2C0_SDA, Pins::I2C0_SCL);
  Wire1.begin(Pins::I2C1_SDA, Pins::I2C1_SCL);
  //sanity check for pressure sensors
  Serial.printf("P1 detected on Wire:  %s\n", pressure1.begin() ? "YES" : "NO");
  Serial.printf("P2 detected on Wire1: %s\n", pressure2.begin() ? "YES" : "NO");
  //Sensors
  hx711.begin();
  moistureSensor.init(Pins::MOISTURE, 620, 175); // IMPORTANT TO CALIBRATE AND INTRODUCE DRY AND WET VALUES FOR MOISTURE SENSOR
  moistureSensor.setSaturationThreshold(80); //Set saturation threshold for moisture sensor
  
  //Actuators
  pump.init(Pins::PUMP);
  buzzer.init(Pins::BUZZER);
  pump.setPumpSpeed(100.0f);
  //Set atmospheric pressure
  pressure1.readPressureMmHg(atmospheric_pressure);

  //load cell
  hx711.setCalibrationFactor(1.0f);
  //valve 
  valve.begin();
  // Load cell calibration
  hx711.setCalibrationFactor(1.0f);
  color.begin();
    
}
bool pepe=false;
//Main code here
void loop() {
  float p1,p2;
  uint16_t c=0;
  uint8_t rgb[3]={0};
  bool ok=pressure1.readPressureMmHg(p1); 
  bool ok2=pressure2.readPressureMmHg(p2); 
  bool ok_c=color.readRGB(rgb,c);
  //all update logic here
  buzzer.update();
  valve.update();
  if (millis()-last_update>=ts){ //Sampling 
      //Read sensors
      bluetooth.sendString("Cycle...");
      Serial.print("Sensor 1: ");
      Serial.println(p1);

      Serial.print("Sensor 2: ");
      Serial.println(p2);
      Serial.print("Moisture level %: "); Serial.println(moistureSensor.readMoisture());
      if (ok_c) {
            Serial.printf("R: %u | G: %u | B: %u | C: %u\n",
                          rgb[0], rgb[1], rgb[2], c);

            Serial.println(color.classifyColor(rgb, c));
        } else {
            Serial.println("ERROR: Color reading failed");
        }
      //PID calculation
      //pump_speed=pid.calculate_correction(620.0f, p1, ts/1000.0f);
      //Serial.println("Current speed"); 
      //Serial.println(pump_speed);
      //pump.setPumpSpeed(50);
      //Update actuators
      //Send info
      //moistureSensor.readMoisture();
      last_update=millis(); //Update time
  }
  
}

/*
void setup() {
    Serial.begin(115200);
    hx711.begin();

    // 1. Tare the scale
    Serial.println("Remove all weight");
    delay(5000);

    hx711.tare();
    Serial.println("Tare completed");

    // 2. Place known mass
    Serial.println("Place known mass on scale");
    delay(10000);

    float knownMass = 171.0f; // Known mass in grams

    // 3. Average 20 measurements
    float reading = 0.0f;

    for (int i = 0; i < 20; i++) {
        reading += hx711.getWeight();
        delay(100);
    }

    reading /= 20.0f;

    // 4. Calculate calibration factor
    float calibrationFactor = reading / knownMass;

    Serial.print("Calibration factor: ");
    Serial.println(calibrationFactor, 6);

    // 5. Apply calibration factor
    hx711.setCalibrationFactor(calibrationFactor);
}

void loop() {
    Serial.print("Mass: ");
    Serial.print(hx711.getWeight(), 2);
    Serial.println(" g");

    delay(500);
}
*/
///////////////Main.c functions///////////////////////////////////
//flow estimation function

float estimateFlow(float previousMass, float currentMass, float deltaTime, float density){
  if (deltaTime <=0 || density <=0){
    Serial.println("wrong deltaTime or density");
    return 0.0f; 
  }
  //Calculate flow rate based on mass change over time
  float massChange=currentMass-previousMass;
  float flowRate=massChange/(density * deltaTime); //in grams per second
  return flowRate;
}