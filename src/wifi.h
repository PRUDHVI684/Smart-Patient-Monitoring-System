#ifndef WIFI_H
#define WIFI_H
#include "types.h"
void wifi_init(void);
void wifi_task(void);
void wifi_queue_control_write(void);
u8 wifi_cloud_online(void);
const char *wifi_status_text(void);
#endif
