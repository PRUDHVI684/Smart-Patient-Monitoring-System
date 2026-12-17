#ifndef APP_CONFIG_H
#define APP_CONFIG_H
/* Board-specific constants: check against the actual Vector LPC2148 board. */
#define CPU_HZ                 60000000UL
#define PCLK_HZ                15000000UL
#define UART_BAUD              9600UL /* Same as ThermoSet UART0; verify ESP-01 firmware baud */
/* UART1 TX diagnostics on P0.8: keypad is on PORT 1, so no pin conflict.
   Wire UART1 TX P0.8 -> external 3.3V USB-TTL RX and common GND.
   UART0 belongs exclusively to ESP-01 during normal operation. */
#define UART1_DEBUG_ENABLE     1
#define UART1_DEBUG_BAUD       9600UL
#define RTC_USE_EXTERNAL_32K   0 /* 0=PCLK (no power-off hold); 1=RTC crystal + VBAT required */
#define UI_IDLE_TIMEOUT_MS     15000UL
/* Requested demo PIN (four digits). Insecure for real-world deployments. */
#define ADMIN_PIN              "0000"
#define ADMIN_PIN_LENGTH       4U
#define ADMIN_MAX_TRIES        3U
#define ADMIN_LOCKOUT_MS       60000UL
/* Back up the calendar date no more than once per day in normal operation. */
#define RTC_BACKUP_CHECK_MS    30000UL
#define BUZZER_ACTIVE_HIGH     1 /* set 0 for active-low buzzer driver */
#define LED_ACTIVE_HIGH        1
#define BUZZER_STARTUP_TEST    1 /* 160-ms power-on diagnostic chirp */
#define I2C_HZ                 100000UL
#define SAMPLE_RATE_HZ         50U
#define PPG_WINDOW             250U
#define SENSOR_POLL_MS         25UL
#define DISPLAY_PERIOD_MS      350UL
#define CONTROL_POLL_MS        60000UL
#define ALERT_CONFIRM_COUNT    3U
#define ALERT_RECOVER_COUNT    3U
#define HR_HYSTERESIS_BPM      3U
#define SPO2_HYSTERESIS        2U
#define FINGER_IR_MIN          40000UL  /* tune for sensor/module/LED current */

#define WIFI_SSID              "Nithin"
#define WIFI_PASSWORD          "12345678"
/* Separate patient channel; use demonstration data only. */
#define PATIENT_WRITE_API_KEY "LFARQVCUS2VE6TO6"
#define PATIENT_UPLOAD_MS 20000UL
#define CONTROL_WRITE_RETRY_MS 20000UL
#define PATIENT_DEMO_MODE 0 /* 1: synthetic readings, never real measurements */
/* Control channel: remote threshold configuration, Fields 1 to 5. */
#define CONTROL_READ_API_KEY   "DI794THL16AL785N"
#define CONTROL_WRITE_API_KEY  "G7L9UUJWF43M77V9"
#define CONTROL_CHANNEL_ID     "3619993"
/* ESP8266 AT SSL support varies; disabled only for isolated lab tests. */
#define ESP_USE_TLS            0 /* INSECURE lab-only HTTP; never use real patient data */

/* EEPROM layout: thresholds at 0/128; calendar at 256/384.
   Date restoration does NOT reconstruct elapsed time without RTC backup power. */
/* WIRING MATCHES YOUR THERMOSET CONNECT BOARD WHERE POSSIBLE.
   P1.16...P1.23: 4x4 keypad, P0.16: EINT0, P0.30: buzzer.
   Both SSD1306 and MAX30102 use I2C0; AT25LC512 uses SPI0. */
#define EEPROM_CS_PIN          7U
#define KEYPAD_R0_PIN          16U  /* PORT 1, not PORT 0 */
#define KEYPAD_R1_PIN          17U
#define KEYPAD_R2_PIN          18U
#define KEYPAD_R3_PIN          19U
#define KEYPAD_C0_PIN          20U
#define KEYPAD_C1_PIN          21U
#define KEYPAD_C2_PIN          22U
#define KEYPAD_C3_PIN          23U
#define EINT0_PIN              16U  /* PORT 0 */
#define LED_PIN                18U  /* PORT 0, confirm board LED wiring */
#define BUZZER_PIN             30U  /* PORT 0, same as ThermoSet */
#define SENSOR_I2C_ADDR        0x57U
#define OLED_I2C_ADDR          0x3CU
#endif

