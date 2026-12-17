# Smart Patient Monitoring System

ARM7-based embedded IoT prototype designed for real-time heart rate and blood oxygen saturation (SpO₂) monitoring using the LPC2148 microcontroller.

## Block Diagram

![Smart Patient Monitoring System Block Diagram](Circuit/block_diagram.png)

## Project Overview

The MAX30102 sensor acquires optical measurements for heart rate and SpO₂ estimation. The LPC2148 processes measurements and displays them with RTC date and time on an SSD1306 OLED. Configurable thresholds control LED and buzzer alerts. The ESP-01S provides ThingSpeak connectivity for remote monitoring and threshold configuration.

## Problem Statement

Periodic manual observation can leave gaps between patient measurements. This educational prototype explores continuous local monitoring, configurable alerts and remote visibility using a resource-constrained microcontroller.

## Project Objectives

- Develop modular register-level drivers without relying on a high-level hardware abstraction framework.
- Integrate sensing, display, persistent settings and wireless communication on a single ARM7 platform.
- Separate measurement acquisition from user configuration and cloud communication.
- Provide local alerts independently of internet availability.

## Key Features

- Continuous heart rate and SpO₂ monitoring.
- RTC-based date and time display.
- Configurable threshold-based LED and buzzer alerts.
- ThingSpeak data uploads at a planned 20-second interval.
- Local settings through an external interrupt switch and 4×4 keypad.
- Password-protected settings with a 60-second lockout after three incorrect attempts.
- Non-volatile threshold storage in SPI EEPROM.
- Local monitoring designed to continue during Wi-Fi failures.

## Hardware Components

| Component | Purpose |
|---|---|
| LPC2148 | ARM7TDMI-S microcontroller |
| MAX30102 | Heart rate and SpO₂ sensing |
| SSD1306 OLED | 128×64 display |
| 25LC512 EEPROM | Non-volatile parameter storage |
| ESP-01S | Wi-Fi communication |
| 4×4 keypad | Local configuration |
| Switch | Edit mode activation |
| LED and buzzer | Visual and audible alerts |
| Internal RTC | Date and time tracking |

## Peripheral Interfaces and Pin Configuration

| Interface | Signal | LPC2148 pin |
|---|---|---|
| I2C0 | SCL | P0.2 |
| I2C0 | SDA | P0.3 |
| SPI0 | SCK | P0.4 |
| SPI0 | MISO | P0.5 |
| SPI0 | MOSI | P0.6 |
| SPI0 | EEPROM CS (proposed) | P0.7 |
| UART0 | TXD0 → ESP RX | P0.0 |
| UART0 | RXD0 ← ESP TX | P0.1 |
| GPIO | Keypad rows | P1.16–P1.19 |
| GPIO | Keypad columns | P1.20–P1.23 |
| GPIO | LED | P0.21 |
| GPIO | Buzzer | P0.22 |
| External interrupt | EINT0 edit switch (proposed) | P0.16 |

The MAX30102 and SSD1306 share I2C0. Confirm EEPROM CS and EINT0 assignments against the final firmware. Match the ESP-01S baud rate to the UART0 configuration.

## System Operation

1. Initialize peripheral drivers and load stored settings.
2. Acquire and process MAX30102 sensor measurements.
3. Display valid readings and RTC information on the OLED.
4. Compare valid measurements against configured thresholds and activate alerts when required.
5. Send measurements and alert information to ThingSpeak using ESP-01S AT commands.
6. Allow authorized users to modify settings locally or through the cloud control channel.
7. Save updated thresholds to EEPROM.

## Software Architecture

| Layer | Responsibilities |
|---|---|
| Application | Monitoring loop, scheduling and coordination |
| User interface | OLED display, keypad, settings menu and authentication |
| Processing | Heart rate and SpO₂ estimation, measurement validation and threshold comparison |
| Communication | ESP-01S AT commands and ThingSpeak integration |
| Storage | EEPROM access and persistent settings |
| Peripheral drivers | I2C, SPI, UART0, GPIO, RTC, timers and external interrupts |

The modular design separates hardware access from application logic to simplify testing, maintenance and future extensions.

## Sensor Data Processing

- Acquire red and infrared optical samples from the MAX30102 FIFO.
- Use pulsatile signal information to estimate heart rate.
- Estimate SpO₂ using the red and infrared AC/DC ratio method.
- Validate readings before displaying them or evaluating alert thresholds.
- Treat poor signal quality and missing samples as invalid measurements rather than confirmed abnormal vital signs.

The estimation algorithm requires calibration and comparison against reference instruments before its accuracy can be established.

## Alert Management

The intended alert logic compares valid readings against configurable upper and lower heart rate limits and a lower SpO₂ limit. Persistent abnormal readings activate the LED on P0.21 and buzzer on P0.22. Threshold values are configurable rather than hard-coded clinical recommendations.

## Security and Configuration

- Enter the settings menu using an external interrupt switch.
- Authenticate using the keypad before modifying protected settings.
- Lock access for 60 seconds after three incorrect password attempts.
- Store updated thresholds in non-volatile EEPROM.
- Keep Wi-Fi credentials and ThingSpeak API keys outside public source files.

Local password protection is a prototype access-control mechanism, not a comprehensive security solution.

## ThingSpeak Cloud Integration

The ESP-01S communicates with the LPC2148 through UART0 using AT commands. The intended cloud interface supports periodic measurement uploads, alert visualization and authorized threshold updates through a separate control channel.

Suggested five monitoring fields:

| Field | Data |
|---|---|
| 1 | Heart rate (BPM) |
| 2 | SpO₂ (%) |
| 3 | Heart rate alert status |
| 4 | SpO₂ alert status |
| 5 | Overall alert status |

This is a proposed field mapping; configure it to match the actual firmware and ThingSpeak channel. The planned upload interval is 20 seconds.

## Fault Handling and Reliability

- Continue local sensing and alerts when Wi-Fi is unavailable.
- Use communication timeouts to avoid indefinite peripheral waits.
- Reject invalid sensor measurements and out-of-range configuration values.
- Verify EEPROM write completion and readback.
- Provide stable 3.3 V power for ESP-01S and appropriate decoupling near modules.

These are design goals and verification targets; complete fault recovery has not been established.

## Technologies and Tools

- Embedded C and register-level programming
- ARM7TDMI-S / LPC2148
- I2C, SPI, UART, GPIO, RTC, timers and external interrupts
- Keil µVision4 and Flash Magic
- ThingSpeak IoT platform

## Getting Started

1. Open the Keil project using µVision4.
2. Verify hardware connections and pin definitions against the source code.
3. Configure Wi-Fi credentials and ThingSpeak API keys locally; never commit real credentials.
4. Build the project and program the LPC2148 using Flash Magic.
5. Test individual peripherals before testing the complete system.

## Repository Structure

```text
Smart-Patient-Monitoring-System/
├── src/                     # Firmware and peripheral drivers
├── Documentation/           # Project documentation
├── Images/
│   └── block_diagram.webp   # Original system block diagram
├── Circuit/                 # Circuit documentation, if available
├── README.md
└── .gitignore
```

This is the recommended repository layout. Preserve existing Keil source paths when necessary.

## Testing and Debugging

| Test | Status / verification target |
|---|---|
| SSD1306 display | Basic display operation previously verified |
| Internal RTC | Hardware operation previously verified |
| MAX30102 | Device identification observed; FIFO and measurement accuracy require verification |
| SPI EEPROM | Write/read persistence requires verification |
| UART0 and ESP-01S | Verify AT responses and cloud uploads with final configuration |
| Keypad and authentication | Verify key detection, password checks and lockout |
| LED and buzzer | Verify output behavior for valid abnormal readings |
| Network failure | Verify uninterrupted local monitoring |
| Power stability | Verify operation during Wi-Fi transmission and sensor activity |

## Engineering Challenges

- Sharing I2C between the OLED and optical sensor without bus conflicts.
- Debugging sensor identification and FIFO availability.
- Verifying SPI EEPROM write-enable, busy status and readback behavior.
- Matching UART baud rate and handling ESP-01S responses.
- Investigating supply fluctuations and unexpected resets during module integration.
- Maintaining responsive monitoring while navigating configuration menus.

## Technical Learning Outcomes

- ARM7 register-level peripheral configuration and pin multiplexing.
- Serial communication protocols and hardware interfacing.
- Modular Embedded C firmware development.
- Interrupt-driven input handling and timer-based scheduling.
- Non-volatile memory management and IoT integration.
- Systematic hardware and firmware debugging.

## Potential Applications

- Educational embedded healthcare prototypes.
- IoT-based vital-sign visualization demonstrations.
- Laboratory exercises in sensor interfacing and remote monitoring.

## Future Enhancements

- Improve signal filtering and motion artifact rejection.
- Add calibrated measurement validation and signal-quality indicators.
- Implement robust network reconnection and offline data buffering.
- Add secure communication and stronger configuration authentication.
- Develop a dedicated PCB and battery-backed power supply.
- Introduce automated firmware tests and long-duration reliability testing.

## Project Status and Limitations

This README describes the intended prototype functionality. Complete hardware integration, measurement accuracy, EEPROM persistence, cloud communication and alert behavior require verification. This educational prototype is not a clinically validated medical device and must not be used for clinical decisions.

## Author

Prudhvi Edurupaka
