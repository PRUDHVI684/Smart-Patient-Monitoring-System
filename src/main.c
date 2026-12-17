#include <LPC21xx.h>
#include "app_config.h"
#include "board.h"
#include "interrupt.h"
#include "uart.h"
#include "i2c.h"
#include "spi.h"
#include "rtc.h"
#include "keypad_defines.h"
#include "max30102.h"
#include "ppg.h"
#include "oled.h"
#include "settings.h"
#include "alert.h"
#include "esp01.h"
#include "menu.h"

/* Firmware for educational patient-monitoring prototype only.
   Hardware pinout follows ThermoSet Connect for keypad/interrupt/buzzer.
   Do not reset RTC time/date every time the board starts. */
int main(void)
{
    unsigned long sensor_time=0;
    unsigned long display_time=0;
    unsigned long sensor_retry_time=0;
    unsigned char sensor_ready, display_ready;
    measurement_t patient;
    char key;

    init_board();
    board_buzzer_startup_test();
    init_interrupt();
    init_uart();
    init_i2c();
    init_spi();
    init_rtc(); /* load backed-up calendar from EEPROM if RTC date was lost */
    init_keypad();
    settings_init();
    alert_init();
    init_ppg();
    init_menu();

    display_ready=oled_init();
    sensor_ready=max30102_init();
    init_esp01();
    uart_debug_send("PATIENT MONITOR V7 START\r\n");
    if(!display_ready) uart_debug_send("OLED: NO ACK - CHECK I2C\r\n");
    if(!sensor_ready) uart_debug_send("MAX30102: NO ACK/ID - CHECK I2C\r\n");

    while(1)
    {
        unsigned long now=millis();
        /* Sensor measurement first: Wi-Fi functions do not block the loop. */
        if((unsigned long)(now-sensor_time)>=SENSOR_POLL_MS)
        {
            sensor_time=now;
            if(sensor_ready && !max30102_poll(ppg_add_sample))
            {
                sensor_ready=0;
                ppg_invalidate();
                sensor_retry_time=now;
                uart_debug_send("MAX30102: READ ERROR\r\n");
            }
        }
        if(!sensor_ready && (unsigned long)(now-sensor_retry_time)>=3000UL)
        {
            sensor_retry_time=now;
            sensor_ready=max30102_init();
            ppg_invalidate();
        }
        rtc_backup_task(); /* save date only when it changes */
        ppg_get(&patient);
        alert_update(&patient,settings_get());
        alert_outputs();

        /* Same keypad menu concept as ThermoSet; EINT0 only sets a flag. */
        key=keypad_poll();
        menu(key,board_take_config_request());

        /* Refresh latest snapshot; network scheduler handles both channels. */
        esp01_set_patient(&patient);
        esp01_task();
        if(display_ready && (unsigned long)(now-display_time)>=DISPLAY_PERIOD_MS)
        {
            display_time=now;
            menu_display(&patient,esp01_online());
        }
    }
}

