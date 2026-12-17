#include "app_config.h"
#include "board.h"
#include "alert.h"
static alert_state_t alarm;
static u8 hr_bad,sp_bad,hr_good,sp_good;
static u8 hr_candidate,sp_candidate;
static u32 last_sample_ms;
void alert_init(void)
{
    alarm.active=alarm.hr_code=alarm.spo2_code=0U;
    hr_bad=sp_bad=hr_good=sp_good=0U;
    hr_candidate=sp_candidate=0U;last_sample_ms=0UL;
}
void alert_update(const measurement_t *m,const thresholds_t *s)
{
    u8 h=0U,o=0U;
    if(!m->valid || m->sample_time_ms==last_sample_ms)return;
    last_sample_ms=m->sample_time_ms;
    if(m->hr<s->hr_low)h=1U;
    else if(m->hr>s->hr_high)h=2U;
    if(m->spo2<s->spo2_low)o=1U;
    if(h != 0U) {
        hr_good=0U;
        if(h==hr_candidate) {if(hr_bad<ALERT_CONFIRM_COUNT)hr_bad++;}
        else {hr_candidate=h;hr_bad=1U;}
        if(hr_bad>=ALERT_CONFIRM_COUNT)alarm.hr_code=h;
    } else {
        hr_bad=0U;hr_candidate=0U;
        if(alarm.hr_code==0U) hr_good=0U;
        else if(m->hr>=s->hr_low+HR_HYSTERESIS_BPM &&
                m->hr+HR_HYSTERESIS_BPM<=s->hr_high) {
            if(++hr_good>=ALERT_RECOVER_COUNT){alarm.hr_code=0U;hr_good=0U;}
        } else hr_good=0U;
    }
    if(o!=0U) {
        sp_good=0U;
        if(sp_candidate==o) {if(sp_bad<ALERT_CONFIRM_COUNT)sp_bad++;}
        else {sp_candidate=o;sp_bad=1U;}
        if(sp_bad>=ALERT_CONFIRM_COUNT)alarm.spo2_code=o;
    } else {
        sp_bad=0U;sp_candidate=0U;
        if(alarm.spo2_code==0U)sp_good=0U;
        else if(m->spo2>=s->spo2_low+SPO2_HYSTERESIS) {
            if(++sp_good>=ALERT_RECOVER_COUNT){alarm.spo2_code=0U;sp_good=0U;}
        } else sp_good=0U;
    }
    alarm.active=(u8)((alarm.hr_code!=0U)||(alarm.spo2_code!=0U));
}
const alert_state_t *alert_get(void){return &alarm;}
void alert_outputs(void)
{
    u32 phase=millis()%600UL;
    board_alert_led(alarm.active);
    /* An ACTIVE BUZZER/driver produces audible pulses with DC switching. */
    board_alert_buzzer((u8)(alarm.active && phase<300UL));
}
