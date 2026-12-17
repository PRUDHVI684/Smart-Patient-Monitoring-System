#include <math.h>
#include "app_config.h"
#include "board.h"
#include "ppg.h"
/* Basic educational PPG estimator. NOT a validated medical SpO2 algorithm. */
static u32 rbuf[PPG_WINDOW], ibuf[PPG_WINDOW];
static u16 index_now,filled,new_samples;
static measurement_t latest;
static u32 red_at(u16 idx) {return rbuf[(u16)((index_now+idx)%PPG_WINDOW)];}
static u32 ir_at(u16 idx) {return ibuf[(u16)((index_now+idx)%PPG_WINDOW)];}
static u32 avg5(u16 idx)
{
    u16 i; u32 total=0UL;
    for(i=0U;i<5U;i++) total+=ir_at((u16)(idx+i));
    return total/5UL;
}
static void calculate(void)
{
    double avg_r=0.0,avg_i=0.0,var_r=0.0,var_i=0.0;
    double ratio,oxygen;
    u32 min_i=0xFFFFFFFFUL,max_i=0UL,threshold;
    u16 i,peaks=0U,prev=0U,interval_sum=0U;
    u32 a,b,c;
    /* Each window is 5 seconds of 50 sps. Ordered by physical ring index. */
    for(i=0U;i<PPG_WINDOW;i++) { avg_r+=red_at(i);avg_i+=ir_at(i);
        if(ir_at(i)<min_i)min_i=ir_at(i);
        if(ir_at(i)>max_i)max_i=ir_at(i);
    }
    avg_r/=PPG_WINDOW;avg_i/=PPG_WINDOW;
    latest.finger=(u8)(avg_i>=FINGER_IR_MIN);
    latest.valid=0U;
    latest.sample_time_ms=millis();
    if(!latest.finger || (max_i-min_i)<500U || avg_r<1000.0) return;
    for(i=0U;i<PPG_WINDOW;i++) {
        double dr=(double)red_at(i)-avg_r,di=(double)ir_at(i)-avg_i;
        var_r+=dr*dr;var_i+=di*di;
    }
    if(var_r<10000.0 || var_i<10000.0) return;
    ratio=(sqrt(var_r)/avg_r)/(sqrt(var_i)/avg_i);
    /* Illustrative ratio mapping; calibration against reference oximeter is mandatory. */
    oxygen=110.0-(25.0*ratio);
    if(oxygen<70.0 || oxygen>100.0) return;
    threshold=(u32)(avg_i + ((double)max_i-avg_i)*0.35);
    /* Peak identification on 5-sample smoothed IR, ignore edges. */
    for(i=3U;i<PPG_WINDOW-3U;i++) {
        a=avg5((u16)(i-3U)); b=avg5((u16)(i-2U)); c=avg5((u16)(i-1U));
        if(b>a && b>=c && b>threshold) {
            if(peaks==0U) { prev=i;peaks=1U; }
            else if((u16)(i-prev)>=15U) {
                if((u16)(i-prev)>75U) { peaks=1U;interval_sum=0U; }
                else { interval_sum+=(u16)(i-prev);peaks++; }
                prev=i;
            }
        }
    }
    if(peaks<3U || interval_sum==0U) return;
    latest.hr=(u16)((60UL*SAMPLE_RATE_HZ*(peaks-1U)+interval_sum/2U)/interval_sum);
    latest.spo2=(u8)(oxygen+0.5);
    if(latest.hr<40U || latest.hr>200U) return;
    latest.valid=1U;
}
void ppg_init(void)
{
    u16 i; index_now=filled=new_samples=0U;
    for(i=0U;i<PPG_WINDOW;i++){rbuf[i]=0UL;ibuf[i]=0UL;}
    latest.hr=0U;latest.spo2=0U;latest.valid=0U;latest.finger=0U;latest.sample_time_ms=0UL;
}
void ppg_add_sample(u32 red,u32 ir)
{
    rbuf[index_now]=red;ibuf[index_now]=ir;
    index_now=(u16)((index_now+1U)%PPG_WINDOW);
    if(filled<PPG_WINDOW)filled++;
    if(filled==PPG_WINDOW) {
        new_samples++;
        if(new_samples>=SAMPLE_RATE_HZ) {new_samples=0U;calculate();}
    }
}
void ppg_get(measurement_t *m)
{
    *m=latest;
    if((u32)(millis()-m->sample_time_ms)>3000UL) m->valid=0U;
}
void ppg_invalidate(void) { filled=0U;new_samples=0U;latest.valid=0U;latest.finger=0U; }

void init_ppg(void) { ppg_init(); }
