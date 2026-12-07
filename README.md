# Smart Negative Pressure Wound Therapy (NPWT) System

**Georgia Institute of Technology | ECE 6781 / BMED 4781 – Biomedical Sensing Systems | Fall 2026**  
Group 15 – Final Project

## Overview

This project develops a low-cost ESP32-based prototype for negative pressure wound therapy (NPWT). The system combines closed-loop pressure control with continuous monitoring of wound drainage, dressing moisture, and fluid characteristics. It is designed to detect abnormal operating conditions, alert the user, and investigate automatic tubing occlusion removal using a solenoid valve.

The prototype is intended for experimental evaluation using a simulated wound and artificial wound fluids. It is not a clinically validated medical device and must not be used on patients.

## Main Features

- Closed-loop regulation of negative pressure using a PID controller and PWM-controlled vacuum pump.
- Dual pressure sensing for monitoring dressing pressure and detecting potential tubing occlusions.
- Automatic timed purge sequence with pressure recovery verification.
- Dressing saturation detection, audible alarms, and manual confirmation before restarting operation.
- RGB and clear-channel optical measurements for experimental fluid classification.
- Load cell measurements for mass monitoring and volumetric flow estimation.
- Wireless sensor data transmission through Bluetooth Low Energy (BLE).
- Finite-state machine coordinating sensor acquisition, actuator control, and fault handling.

## Hardware

| Component | Function |
| --- | --- |
| ESP32 DevKit | Central microcontroller and BLE communication |
| Two I2C pressure sensors (0x28) | Dressing-side and pump-side pressure measurements |
| Moisture sensor | Dressing saturation monitoring |
| TCS34725 color sensor (0x29) | RGB and clear-channel measurements |
| HX711 and load cell | Mass measurement and flow estimation |
| 12 V DC vacuum pump | Generation of negative pressure |
| Solenoid valve | Experimental tubing purge |
| Buzzer | Audible alarms |

The two pressure sensors share an I2C address and are therefore connected to separate I2C buses. All GPIO assignments are defined in `PinConfig.h` and must match the actual wiring.

## Software Architecture

The firmware is written in C++ using the Arduino framework and PlatformIO. Individual drivers handle hardware-specific operations, while `main.cpp` coordinates the overall system behavior.

| Module | Responsibility |
| --- | --- |
| `main.cpp` | System initialization, sensor acquisition, state machine and flow estimation |
| `PinConfig.h` | GPIO configuration |
| `PressureSensorDriver` | I2C pressure acquisition and conversion to mmHg |
| `MoistureSensorDriver` | Moisture calibration and saturation detection |
| `ColorSensorDriver` | RGB acquisition and experimental fluid classification |
| `HX711Driver` | Load cell acquisition, calibration and tare |
| `PIDController` | Proportional, integral and derivative control |
| `PumpDriver` | PWM pump control |
| `ValveDriver` | Valve control and timed, non-blocking purge |
| `BuzzerDriver` | Audible alarm patterns |
| `BluetoothManager` | BLE communication and sensor data transmission |

### System States (main_testing logic)

Even though the final in class demo showed specific parts of the code, the final prototype main code follows a state machine logic to include all the functionalities discussed in the proposal.

| State | Description |
| --- | --- |
| `STARTUP` | Initialize and calibrate sensors; keep actuators disabled until the test setup is ready. |
| `NORMAL` | Acquire measurements, regulate pressure and monitor abnormal conditions. |
| `PURGING` | Suspend normal PID operation and perform a timed valve opening. |
| `VERIFY_PURGE` | Reapply suction and verify pressure recovery and removal of the occlusion. |
| `REPLACEMENT` | Stop the pump, alert the user and wait for dressing replacement confirmation. |
| `FAULT` | Disable actuators, activate the alarm and prevent automatic restart. |

Sensor monitoring and BLE transmission continue across operating states. Fault checks take priority over normal pressure regulation.

## Getting Started

### Requirements

- Visual Studio Code with the PlatformIO IDE extension (or PlatformIO Core)
- ESP32 development board
- Arduino framework for ESP32
- NimBLE-Arduino library
- Project driver headers and `PinConfig.h`

Use the project's existing `platformio.ini` configuration. The PWM drivers use `ledcAttach()` and `ledcWrite()`, so the installed ESP32 Arduino core must support those APIs.

### Build and Upload

1. Clone or download the repository and open its root directory in PlatformIO.
2. Verify the board configuration, library dependencies and GPIO assignments.
3. Connect the ESP32 via USB.
4. Build and upload the selected firmware environment.
5. Open the Serial Monitor at **115200 baud**.

To compile and upload from the terminal:

```bash
pio run
pio run -t upload
pio device monitor -b 115200
```

If separate normal and testing environments are configured, select the desired environment using `pio run -e <environment> -t upload`. Only one file defining `setup()` and `loop()` should be included in each build.

### Calibration and Configuration

Before enabling pump or valve operation, verify both pressure sensors at atmospheric pressure, calibrate the load cell with a known mass, tare the empty collection vessel, and characterize moisture and optical readings using the simulated-wound setup.

The integration firmware uses the following initial settings. These are prototype settings, not clinical recommendations.

| Parameter | Value / units |
| --- | --- |
| Target gauge pressure | -125 mmHg |
| Nominal sampling period | 100 ms |
| Saturation threshold | 80% (provisional) |
| Replacement threshold | 70% (provisional) |
| Occlusion threshold | about 30 (mmHg) |
| Vacuum and positive pressure limits | 550 (mmHg abs) |
| Maximum pump command | 100 (% PWM duty cycle) |
| Purge duration and recovery timeout | To be validated (ms) |
| HX711 calibration factor | Measured counts/g |
| Fluid density | preset based on fluid (g/mL)|

The integration firmware disables actuation by default (`ENABLE_BENCH_ACTUATION = false`). Keep it disabled during sensor testing and only enable it on the simulated-wound rig after validating the required settings and actuator behavior.

### Serial Commands

| Command | Action |
| --- | --- |
| `s` | Request the start of a configured bench test |
| `r` | Confirm that the dressing has been replaced and the sensor reinstalled |
| `x` | Stop operation and enter the latched fault state |

A low moisture reading alone is not sufficient to restart operation because removing the sensor can also produce a dry reading.

## Data Acquisition and BLE

The current BLE implementation transmits seven 32-bit floating-point values in the following order:

```text
[P1, P2, flow, moisture, R, G, B]
```

Pressure is reported in mmHg (gauge pressure in the integration firmware), flow in mL/s, moisture in percent, and RGB on a 0–255 scale. The BLE characteristic carries binary floats, not a text or CSV message. Additional information, including differential pressure, mass, fluid classification, PWM command, valve command state and system state, is reported through the Serial Monitor.

### Flow Estimation

Volumetric flow is estimated from the change in collected fluid mass:

$$
Q = \frac{m_{\mathrm{current}} - m_{\mathrm{previous}}}{\rho \Delta t}
$$

where mass is in grams, fluid density is in g/mL, and elapsed time is in seconds. The resulting flow is expressed in mL/s. This sign convention assumes that the collection vessel gains mass.

### Fluid Classification

The optical classifier targets four artificial drainage-fluid categories:

| Class | Simulated appearance |
| --- | --- |
| `CLEAR_YELLOW` | Clear yellow |
| `OPAQUE_BROWN` | Opaque brown |
| `CLEAR_GREEN` | Clear green |
| `CLEAR_RED` | Clear red |
| `UNKNOWN` | Unclassified or insufficient optical data |

Classification is based on RGB ratios and clear-channel intensity. It requires calibration under controlled lighting and does not provide a clinical diagnosis.

## Experimental Validation

The prototype should be evaluated on a simulated wound by measuring:

- Pressure regulation accuracy and stability (project target: within ±5% of the pressure setpoint).
- Moisture sensor response and dressing replacement detection.
- Fluid classification accuracy using artificial drainage samples.
- Load cell calibration and flow estimation accuracy.
- Occlusion detection, purge effectiveness and post-purge pressure recovery.
- Alarm response, fault shutdown and BLE communication.

## Project Status and Limitations

This is an academic prototype under development. PID tuning, sensor calibration, the optical sensor register protocol, purge timing, pneumatic configuration and fault thresholds still require bench verification. The integration firmware has not been verified with a complete hardware build in the available project files. Use an independent physical power cutoff during actuator testing.

## Acknowledgments

Developed as the Group 15 final project for ECE 6781 / BMED 4781 at the Georgia Institute of Technology.
