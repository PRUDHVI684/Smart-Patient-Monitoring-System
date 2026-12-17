#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_config.h"
#include "board.h"
#include "settings.h"
#include "uart.h"
#include "wifi.h"
#include "esp01.h"
#include "alert.h"
#include "rtc.h"
/* Cooperative AT-command client. Never waits for a network reply in a loop. */
#define RESP_MAX 1700U
#define CMD_MAX 200U
#define HTTP_MAX 500U
typedef enum {
    ST_RETRY, ST_AT, ST_ECHO, ST_MODE, ST_JOIN, ST_MUX, ST_READY,
    ST_CONNECT, ST_PROMPT, ST_SENT, ST_REPLY
} net_state_t;
typedef enum { JOB_NONE, JOB_CONTROL_READ, JOB_CONTROL_WRITE, JOB_PATIENT_UPLOAD } job_t;
static net_state_t state;
static job_t job;
static char resp[RESP_MAX],http[HTTP_MAX];
static u16 resp_len,request_len;
static u32 step_started,last_control,last_ok;
static u32 timeout_ms;
static u8 ever_ok;
static u16 last_rx_overflow;
static char cmd[CMD_MAX];
static const char *last_failure="WIFI STARTING";
static u8 wifi_joined;
static u8 request_ready;
static u8 control_write_pending;
static u32 last_patient,last_write,write_version;
static measurement_t patient;
static alert_state_t patient_alert;
static u8 patient_ok;
void esp01_set_patient(const measurement_t *m)
{
    patient=*m;
    patient_alert=*alert_get();
#if PATIENT_DEMO_MODE
    patient.hr=75U;patient.spo2=98U;patient.valid=1U;patient.finger=1U;
    patient_alert.active=0U;patient_alert.hr_code=0U;patient_alert.spo2_code=0U;
#endif
}

/* Human-readable stage appears on the OLED. No secrets in diagnostic logs. */
const char *wifi_status_text(void)
{
    if(strncmp(WIFI_SSID,"REPLACE_WITH",12U)==0 ||
       strncmp(WIFI_PASSWORD,"REPLACE_WITH",12U)==0)
        return "SET WIFI SSID/PASS";
    if(state==ST_RETRY)return last_failure;
    if(state==ST_AT || state==ST_ECHO)return "WIFI: CHECK ESP AT";
    if(state==ST_MODE || state==ST_JOIN)return "WIFI: JOINING";
    if(state==ST_MUX)return "WIFI: CONFIGURING";
    if(state==ST_CONNECT || state==ST_PROMPT || state==ST_SENT || state==ST_REPLY)
        return job==JOB_PATIENT_UPLOAD ? "PATIENT: UPLOAD" : "CTRL: TRANSFER";
    if(wifi_cloud_online())return patient_ok ? "PATIENT: ONLINE" : "CTRL: ONLINE";
    if(wifi_joined)return "WIFI OK CTRL WAIT";
    return "WIFI: OFFLINE";
}

static void reset_resp(void){resp_len=0U;resp[0]=0;}
static void start_cmd(net_state_t new_state,const char *line,u32 timeout)
{
    state=new_state;timeout_ms=timeout;step_started=millis();
    reset_resp();
    if(strncmp(line,"AT+CWJAP=",9U)==0)
        uart_debug_send("TX: JOIN WIFI (credentials hidden)\r\n");
    else {uart_debug_send("TX: ");uart_debug_send(line);uart_debug_send("\r\n");}
    uart_send(line);uart_send("\r\n");
}
static u8 seen(const char *needle){return (u8)(strstr(resp,needle)!=0);}
static u8 expired(void){return (u8)((u32)(millis()-step_started)>=timeout_ms);}
static void retry(void)
{
    wifi_joined=0U;patient_ok=0U;
    uart_debug_send("WIFI: RETRY\r\n");
    state=ST_RETRY;job=JOB_NONE;step_started=millis();timeout_ms=8000UL;
    reset_resp();
}
static void begin_join(void)
{
    snprintf(cmd,sizeof(cmd),"AT+CWJAP=\"%s\",\"%s\"",WIFI_SSID,WIFI_PASSWORD);
    start_cmd(ST_JOIN,cmd,40000UL);
}
static void next_setup(void)
{
    if(state==ST_AT)start_cmd(ST_ECHO,"ATE0",2000UL);
    else if(state==ST_ECHO)start_cmd(ST_MODE,"AT+CWMODE=1",3000UL);
    else if(state==ST_MODE)begin_join();
    else if(state==ST_JOIN) {
        wifi_joined=1U;
        uart_debug_send("WIFI: ASSOCIATED\r\n");
        start_cmd(ST_MUX,"AT+CIPMUX=0",3000UL);
    }
    else if(state==ST_MUX){
        state=ST_READY;job=JOB_NONE;reset_resp();
        last_control=millis()-CONTROL_POLL_MS; /* fetch settings on join */
    }
}
static void make_control_read(void)
{
    int n=snprintf(http,sizeof(http),
     "GET /channels/%s/feeds/last.json?api_key=%s HTTP/1.0\r\n"
     "Host: api.thingspeak.com\r\nConnection: close\r\nUser-Agent: LPC2148-Edu/1.0\r\n\r\n",
     CONTROL_CHANNEL_ID,CONTROL_READ_API_KEY);
    request_ready=(u8)(n>0 && n<(int)sizeof(http));
}
/* Write the LPC2148's locally saved thresholds back to the SAME control channel.
   This is queued only after a successful local EEPROM save; no periodic uploads. */
static void make_control_write(void)
{
    const thresholds_t *t=settings_get();
    char body[220];
    int b,n;
    write_version=t->version;
    b=snprintf(body,sizeof(body),
       "api_key=%s&field1=%u&field2=%u&field3=%u&field4=%lu&field5=1",
       CONTROL_WRITE_API_KEY,(unsigned)t->hr_high,(unsigned)t->hr_low,
       (unsigned)t->spo2_low,(unsigned long)t->version);
    if(b<=0 || b>=(int)sizeof(body)){request_ready=0U;return;}
    n=snprintf(http,sizeof(http),
       "POST /update HTTP/1.0\r\nHost: api.thingspeak.com\r\n"
       "Connection: close\r\nContent-Type: application/x-www-form-urlencoded\r\n"
       "Content-Length: %d\r\nUser-Agent: LPC2148-Edu/1.0\r\n\r\n%s",b,body);
    request_ready=(u8)(n>0 && n<(int)sizeof(http));
}
static void make_patient_upload(void)
{
    char body[280],values[80];
    int b,n;
    u8 valid=patient.valid;
#if !PATIENT_DEMO_MODE
    if((u32)(millis()-patient.sample_time_ms)>3000UL)valid=0U;
#endif
    if(!valid || !patient.finger){request_ready=0U;return;}
    values[0]=0;
    if(valid)snprintf(values,sizeof(values),"&field1=%u&field2=%u&field3=%u&field4=%u&field5=%u",
        (unsigned)patient.hr,(unsigned)patient.spo2,(unsigned)patient_alert.active,
        (unsigned)patient_alert.hr_code,(unsigned)patient_alert.spo2_code);
    b=snprintf(body,sizeof(body),"api_key=%s%s",
        PATIENT_WRITE_API_KEY,values);
    if(b<=0 || b>=(int)sizeof(body)){request_ready=0U;return;}
    n=snprintf(http,sizeof(http),"POST /update HTTP/1.0\r\nHost: api.thingspeak.com\r\n"
        "Connection: close\r\nContent-Type: application/x-www-form-urlencoded\r\n"
        "Content-Length: %d\r\n\r\n%s",b,body);
    request_ready=(u8)(n>0 && n<(int)sizeof(http));
}
static void connect_server(void)
{
#if ESP_USE_TLS
    start_cmd(ST_CONNECT,"AT+CIPSTART=\"SSL\",\"api.thingspeak.com\",443",18000UL);
#else
    start_cmd(ST_CONNECT,"AT+CIPSTART=\"TCP\",\"api.thingspeak.com\",80",10000UL);
#endif
}
static u8 json_integer(const char *name,u32 *value)
{
    char find_key[20];const char *p;char *end;
    unsigned long v;
    snprintf(find_key,sizeof(find_key),"\"%s\"",name);
    p=strstr(resp,find_key);if(!p)return 0U;
    p=strchr(p,':');if(!p)return 0U;p++;
    while(*p==' '||*p=='\"')p++;
    if(*p<'0'||*p>'9')return 0U;
    v=strtoul(p,&end,10);
    if(p==end)return 0U;
    *value=(u32)v;return 1U;
}
static void apply_remote_config(void)
{
    u32 high,low,oxygen,version,status;
    thresholds_t cfg;
    if(!json_integer("field1",&high) || !json_integer("field2",&low) ||
       !json_integer("field3",&oxygen)||!json_integer("field4",&version)||
       !json_integer("field5",&status))return;
    if(status!=1UL || high>255UL || low>255UL || oxygen>255UL)return;
    cfg.hr_high=(u8)high;cfg.hr_low=(u8)low;cfg.spo2_low=(u8)oxygen;
    cfg.version=version;
    /* Local changes also increment version: older cloud writes do not win. */
    if((s32)(cfg.version-settings_get()->version)>0)settings_apply(&cfg);
}
static u8 write_entry_accepted(void)
{
    const char *p=strstr(resp,"\r\n\r\n");
    unsigned long id;char *end;
    if(!p)return 0U;
    p+=4;
    while(*p=='\r'||*p=='\n'||*p==' ')p++;
    if(*p<'0'||*p>'9')return 0U;
    id=strtoul(p,&end,10);
    return (u8)(end!=p && id>0UL && (*end==0 || *end=='\r' || *end=='\n') && !seen("Transfer-Encoding: chunked") && !seen("transfer-encoding: chunked"));
}
static void finish_http(void)
{
    u8 ok=(u8)(seen("HTTP/1.1 200") || seen("HTTP/1.0 200"));
    if(job==JOB_CONTROL_READ && ok){apply_remote_config();last_ok=millis();ever_ok=1U;}
    else if(job==JOB_CONTROL_WRITE || job==JOB_PATIENT_UPLOAD){
        ok=(u8)(ok && write_entry_accepted());
        if(job==JOB_CONTROL_WRITE){
            if(ok && settings_get()->version==write_version)control_write_pending=0U;
            uart_debug_send(ok?"CTRL WRITE: ACCEPTED\r\n":"CTRL WRITE: REJECTED\r\n");
        }else{
            patient_ok=ok;
            uart_debug_send(ok?"PATIENT: ACCEPTED\r\n":"PATIENT: REJECTED\r\n");
        }
        if(ok){last_ok=millis();ever_ok=1U;}
    }else uart_debug_send("CTRL: HTTP ERROR\r\n");
    job=JOB_NONE;state=ST_READY;reset_resp();
}
void wifi_init(void)
{
    state=ST_RETRY;job=JOB_NONE;
    last_patient=millis()-PATIENT_UPLOAD_MS;last_write=millis()-CONTROL_WRITE_RETRY_MS;patient_ok=0U;
    last_control=last_ok=0UL;ever_ok=0U;request_ready=0U;control_write_pending=0U;
    last_rx_overflow=uart_overflow_count();
    wifi_joined=0U;last_failure="WIFI STARTING";
    step_started=millis()-9000UL;timeout_ms=8000UL;
    reset_resp();
}
u8 wifi_cloud_online(void)
{return (u8)(ever_ok && (u32)(millis()-last_ok)<90000UL);}
void wifi_task(void)
{
    u8 c;u32 now=millis();
    uart_service();
    if(uart_overflow_count()!=last_rx_overflow){
        /* A lost UART byte can corrupt HTTP/JSON. Discard this transaction. */
        last_rx_overflow=uart_overflow_count();
        while(uart_get(&c)) { }
        last_failure="WIFI UART OVERFLOW";
        retry();return;
    }
    while(uart_get(&c)) {
        if(resp_len<RESP_MAX-1U){resp[resp_len++]=(char)c;resp[resp_len]=0;}
        else {
            /* Keep latest tail; control JSON might otherwise be truncated. */
            memmove(resp,resp+200U,RESP_MAX-201U);
            resp_len=RESP_MAX-201U;
            resp[resp_len++]=(char)c;resp[resp_len]=0;
        }
    }
    if(state==ST_RETRY){
        if(expired())start_cmd(ST_AT,"AT",2500UL);
        return;
    }
    if(seen("WIFI DISCONNECT")) {
        last_failure="WIFI LOST LINK";
        retry();return;
    }
    if(state==ST_READY) {
        /* Local admin writes take priority; otherwise poll the same channel. */
        if(control_write_pending && (u32)(now-last_write)>=CONTROL_WRITE_RETRY_MS) {
            last_write=now;
            job=JOB_CONTROL_WRITE;make_control_write();
            if(request_ready)connect_server();
            else {uart_debug_send("CTRL WRITE: BUILD ERROR\r\n");job=JOB_NONE;}
        } else if((u32)(now-last_patient)>=PATIENT_UPLOAD_MS) {
            last_patient=now;job=JOB_PATIENT_UPLOAD;make_patient_upload();
            if(request_ready)connect_server();
            else {uart_debug_send("PATIENT: SKIPPED OR BUILD ERROR\r\n");job=JOB_NONE;}
        } else if((u32)(now-last_control)>=CONTROL_POLL_MS) {
            last_control=now;job=JOB_CONTROL_READ;make_control_read();
            if(request_ready)connect_server();
            else {uart_debug_send("CTRL: REQUEST TOO LONG\r\n");job=JOB_NONE;}
        }
        return;
    }
    if(seen("busy p...") || seen("ERROR") || seen("FAIL")){
        last_failure=(state==ST_JOIN)?"WIFI JOIN FAILED":"ESP AT ERROR";
        retry();return;
    }
    if(expired()) {
        if(state==ST_REPLY && (seen("HTTP/1.1 200")||seen("HTTP/1.0 200")))finish_http();
        else {
            if(state==ST_AT || state==ST_ECHO)last_failure="ESP NO AT RESPONSE";
            else if(state==ST_JOIN)last_failure="WIFI JOIN TIMEOUT";
            else if(state==ST_CONNECT)last_failure="CLOUD CONN TIMEOUT";
            else last_failure="CLOUD OP TIMEOUT";
            retry();
        }
        return;
    }
    if(state==ST_AT || state==ST_ECHO || state==ST_MODE || state==ST_JOIN || state==ST_MUX) {
        if(seen("\r\nOK\r\n")) {
            uart_debug_send("RX: OK\r\n");
            next_setup();
        }
    } else if(state==ST_CONNECT) {
        if(seen("\r\nOK\r\n") || seen("\r\nCONNECT\r\n")) {
            request_len=(u16)strlen(http);
            snprintf(cmd,sizeof(cmd),"AT+CIPSEND=%u",request_len);
            start_cmd(ST_PROMPT,cmd,3000UL);
        }
    } else if(state==ST_PROMPT) {
        if(seen(">")) {
            reset_resp();uart_send_n(http,request_len);
            state=ST_SENT;step_started=millis();timeout_ms=10000UL;
        }
    } else if(state==ST_SENT) {
        if(seen("SEND OK")) {
            /* Preserve response bytes if server answered immediately. */
            state=ST_REPLY;step_started=millis();timeout_ms=20000UL;
        }
    } else if(state==ST_REPLY) {
        if(seen("CLOSED") || seen("CLOSE OK"))finish_http();
    }
}

/* Same naming as ThermoSet Connect; state machine avoids 3-second UART blocks. */
void wifi_queue_control_write(void)
{
    if(!control_write_pending)last_write=millis()-CONTROL_WRITE_RETRY_MS;
    control_write_pending=1U;
    uart_debug_send("CTRL WRITE: QUEUED\r\n");
}
void init_esp01(void) { wifi_init(); }
void esp01_task(void) { wifi_task(); }
unsigned char esp01_online(void) { return wifi_cloud_online(); }
const char *esp01_status_text(void) { return wifi_status_text(); }

