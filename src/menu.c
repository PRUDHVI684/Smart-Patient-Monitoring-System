#include <stdio.h>
#include <string.h>
#include "app_config.h"
#include "board.h"
#include "settings.h"
#include "rtc.h"
#include "alert.h"
#include "oled.h"
#include "ui.h"
#include "menu.h"
#include "wifi.h"
/* 4x4 keypad: * BACK (edit->menu->home), D DELETE LAST DIGIT, # SAVE. */
/* Security state: 0 = home, 1 = PIN entry, 2 = authenticated menu. */
static u8 menu_active,edit_mode,digits_count;
static u8 admin_state,pin_digits,wrong_attempts,auth_locked;
static u32 lock_time;
static char pin_input[ADMIN_PIN_LENGTH+1U];
static u32 entry,last_key;
static char message[22],time_digits[15];
static u8 digit(char key){return (u8)(key>='0' && key<='9');}
static u16 take2(const char *v){return (u16)((v[0]-'0')*10+(v[1]-'0'));}
static u16 take4(const char *v){return (u16)(take2(v)*100U+take2(v+2));}
static void clear_input(void)
{entry=0UL;digits_count=0U;time_digits[0]=0;message[0]=0;}
static void clear_pin(void)
{
    u8 i;
    for(i=0U;i<sizeof(pin_input);i++)pin_input[i]=0;
    pin_digits=0U;
}
/* D acts as a backspace, not as an erase-all command. */
static void delete_last_pin_digit(void)
{
    if(pin_digits>0U)pin_input[--pin_digits]=0;
    message[0]=0;
}
static void delete_last_edit_digit(void)
{
    if(digits_count>0U) {
        --digits_count;
        if(edit_mode==4U)time_digits[digits_count]=0;
        else {entry=entry/10UL;time_digits[digits_count]=0;}
    }
    message[0]=0;
}
static void home(void)
{menu_active=edit_mode=admin_state=0U;clear_input();clear_pin();}
void ui_init(void)
{
    menu_active=edit_mode=admin_state=0U;
    wrong_attempts=auth_locked=0U;lock_time=0UL;
    last_key=0UL;clear_input();clear_pin();
}
void ui_process(char key,u8 config_event)
{
    thresholds_t t;
    u32 now=millis();
    if(auth_locked && (u32)(now-lock_time)>=ADMIN_LOCKOUT_MS) {
        auth_locked=0U;wrong_attempts=0U;
    }
    if(config_event && !menu_active) {
        menu_active=1U;admin_state=1U;edit_mode=0U;
        clear_input();clear_pin();last_key=now;
    }
    if(!menu_active)return;
    if((u32)(now-last_key)>=UI_IDLE_TIMEOUT_MS) {home();return;}
    if(!key)return;
    last_key=now;
    if(admin_state==1U) {
        if(key=='*'){home();return;}
        if(auth_locked)return;
        if(key=='D'){delete_last_pin_digit();return;}
        if(digit(key)) {
            message[0]=0;
            if(pin_digits<ADMIN_PIN_LENGTH) {
                pin_input[pin_digits++]=key;
                pin_input[pin_digits]=0;
            }
            return;
        }
        if(key=='#') {
            if(pin_digits==ADMIN_PIN_LENGTH && strncmp(pin_input,ADMIN_PIN,ADMIN_PIN_LENGTH+1U)==0) {
                admin_state=2U;wrong_attempts=0U;
                clear_pin();clear_input();return;
            }
            wrong_attempts++;clear_pin();
            if(wrong_attempts>=ADMIN_MAX_TRIES) {
                auth_locked=1U;lock_time=now;
                strcpy(message,"LOCKED TRY LATER");
            } else strcpy(message,"WRONG ADMIN PIN");
        }
        return;
    }
    if(key=='*') {
        if(edit_mode!=0U){edit_mode=0U;clear_input();}
        else home();
        return;
    }
    if(edit_mode==0U) {
        if(key=='A'||key=='B'||key=='C'||key=='D') {
            edit_mode=(u8)((key=='A')?1U:(key=='B')?2U:(key=='C')?3U:4U);
            clear_input();
        }
        return;
    }
    if(key=='D') {delete_last_edit_digit();return;} /* one digit backspace */
    if(digit(key)) {
        message[0]=0;
        if(edit_mode==4U) {
            if(digits_count<14U) {
                time_digits[digits_count++]=key;
                time_digits[digits_count]=0;
            }
        } else if(digits_count<3U) {
            time_digits[digits_count++]=key;
            time_digits[digits_count]=0;
            entry=entry*10UL+(u32)(key-'0');
        }
        return;
    }
    if(key!='#')return;
    if(edit_mode==4U) {
        if(digits_count!=14U){strcpy(message,"ENTER ALL 14 DIGITS");return;}
        {
            rtc_time_t tm;
            /* DDMMYYYYHHMMSS to match the home DD-MM-YYYY display. */
            tm.day=(u8)take2(time_digits);
            tm.month=(u8)take2(time_digits+2);
            tm.year=take4(time_digits+4);
            tm.hour=(u8)take2(time_digits+8);
            tm.minute=(u8)take2(time_digits+10);
            tm.second=(u8)take2(time_digits+12);
            tm.valid=1U;
            if(rtc_set(&tm)) {home();return;}
        }
        if(rtc_backup_failed())strcpy(message,"DATE EEPROM FAILED");
        else strcpy(message,"INVALID DATE OR TIME");
        return;
    }
    if(digits_count==0U || entry>255UL) {
        strcpy(message,"ENTER 1 TO 3 DIGITS");return;
    }
    t=*settings_get();
    if(edit_mode==1U)t.hr_high=(u8)entry;
    else if(edit_mode==2U)t.hr_low=(u8)entry;
    else t.spo2_low=(u8)entry;
    if(!settings_validate(&t)) {
        /* This is different from an EEPROM fault. Keep the entered digits. */
        if(edit_mode==1U)
            strcpy(message,(t.hr_high<60U || t.hr_high>220U)?
                   "HIGH RANGE 60-220":"HIGH NEEDS LOW+10");
        else if(edit_mode==2U)
            strcpy(message,(t.hr_low<30U || t.hr_low>130U)?
                   "LOW RANGE 30-130":"LOW NEEDS HIGH-10");
        else strcpy(message,"SPO2 RANGE 70-99");
        return;
    }
    ++t.version;
    if(settings_apply(&t)) {wifi_queue_control_write();home();return;}
    strcpy(message,"EEPROM SAVE FAILED");
}
void ui_draw(const measurement_t *m,u8 online)
{
    char text[24];rtc_time_t tm;const alert_state_t *a;
    oled_clear();
    if(menu_active) {
        if(admin_state==1U) {
            u8 i;
            oled_line(0U,"ADMIN LOGIN");
            oled_line(1U,"ENTER 4 DIGIT PIN");
            strcpy(text,"PIN: ");
            for(i=0U;i<pin_digits;i++)text[5U+i]='*';
            text[5U+pin_digits]=0;
            oled_line(3U,text);
            oled_line(5U,"# OK   D DEL");
            oled_line(6U,"* EXIT IDLE 15S");
            if(auth_locked) {
                sprintf(text,"LOCKED %uS",(unsigned int)
                    ((ADMIN_LOCKOUT_MS-(u32)(millis()-lock_time)+999UL)/1000UL));
                oled_line(7U,text);
            } else if(message[0])oled_line(7U,message);
        } else {
        oled_line(0U,"CONFIGURATION");
        if(edit_mode==0U) {
            const thresholds_t *s=settings_get();
            sprintf(text,"A HIGH:%u B LOW:%u",s->hr_high,s->hr_low);
            oled_line(2U,text);
            sprintf(text,"C SPO2:%u D RTC",s->spo2_low);
            oled_line(3U,text);
            oled_line(5U,"* BACK: HOME");
            oled_line(6U,"IDLE 15S: HOME");
        } else {
            if(edit_mode==1U) {
                oled_line(1U,"HIGH HR 60-220");
                sprintf(text,"MIN:%u",(unsigned)(settings_get()->hr_low+10U));
                oled_line(2U,text);
            }
            if(edit_mode==2U) {
                oled_line(1U,"LOW HR 30-130");
                sprintf(text,"MAX:%u",(unsigned)(settings_get()->hr_high-10U));
                oled_line(2U,text);
            }
            if(edit_mode==3U)oled_line(1U,"SPO2 LOW 70-99");
            if(edit_mode==4U)oled_line(1U,"DDMMYYYYHHMMSS");
            if(edit_mode==4U) {
                if(digits_count>0U)strcpy(text,time_digits);
                else strcpy(text,"ENTER DATE AND TIME");
            } else if(digits_count>0U)
                strcpy(text,time_digits); /* preserve leading zeroes during editing */
            else strcpy(text,"ENTER NEW VALUE");
            oled_line(3U,text);
            oled_line(5U,"# SAVE  D DELETE");
            oled_line(6U,"* BACK  IDLE 15S");
            if(message[0])oled_line(7U,message);
        }
        } /* authenticated configuration screen */
    } else {
        oled_line(0U,"PATIENT MONITOR");
        rtc_get(&tm);
        if(tm.valid)sprintf(text,"%02u-%02u-%04u",tm.day,tm.month,tm.year);
        else strcpy(text,"15-12-2026");
        oled_line(1U,text);
        if(m->valid) {
            sprintf(text,"HR: %u BPM",m->hr);oled_line(2U,text);
            sprintf(text,"SPO2: %u%%",m->spo2);oled_line(3U,text);
        } else if(!m->finger)oled_line(2U,"NO FINGER OR SIGNAL");
        else oled_line(2U,"READING UNSTABLE");
        a=alert_get();
        if(a->active)oled_line(4U,"ALERT CHECK PATIENT");
        else if(!m->valid)oled_line(4U,"STATUS DATA INVALID");
        else oled_line(4U,"STATUS NORMAL");
        /* Online is cloud-response status, not simply Wi-Fi association. */
        (void)online;
        oled_line(5U,wifi_status_text());
        if(tm.valid)sprintf(text,"%02u:%02u:%02u",tm.hour,tm.minute,tm.second);
        else strcpy(text,"RTC: SET IN D MENU");
        oled_line(7U,text);
    }
    oled_flush();
}

/* Simple familiar function names. See src/menu.c for the keypad menus. */
void init_menu(void) { ui_init(); }
void menu(char key, unsigned char request) { ui_process(key, request); }
void menu_display(const measurement_t *m, unsigned char online) { ui_draw(m, online); }
