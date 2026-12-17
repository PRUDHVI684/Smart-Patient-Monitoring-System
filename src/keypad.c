#include <LPC21xx.h>
#include "board.h"
#include "keypad_defines.h"
#include "keypad.h"
/* The same 4x4 LUT and row-by-row scan taught in your ThermoSet project. */
static const char LUT[4][4] = {
    {'1','2','3','A'},
    {'4','5','6','B'},
    {'7','8','9','C'},
    {'*','0','#','D'}
};
static char previous_key;
static char stable_key;
static unsigned long key_change_time;
static unsigned long last_scan_time;

void init_keypad(void)
{
    PINSEL2 &= ~(1UL << 3); /* P1.16..P1.25 must be GPIO, not Trace. */
    IODIR1 |= (1UL<<R0)|(1UL<<R1)|(1UL<<R2)|(1UL<<R3);
    IODIR1 &= ~((1UL<<C0)|(1UL<<C1)|(1UL<<C2)|(1UL<<C3));
    IOSET1 = (1UL<<R0)|(1UL<<R1)|(1UL<<R2)|(1UL<<R3);
    previous_key = stable_key = 0;
    key_change_time = last_scan_time = 0UL;
}
void keypad_init(void) { init_keypad(); }

char col_stat(void)
{
    /* Low column means a key is being pressed. Inputs need pull-ups. */
    IOCLR1 = (1UL<<R0)|(1UL<<R1)|(1UL<<R2)|(1UL<<R3);
    return (char)(((IOPIN1 >> 20) & 0x0FUL) == 0x0FUL);
}
char key_val(void)
{
    unsigned int row, col;
    unsigned long rows = (1UL<<R0)|(1UL<<R1)|(1UL<<R2)|(1UL<<R3);
    const unsigned int row_pin[4] = {R0,R1,R2,R3};
    char found = 0;
    for(row=0; row<4; row++)
    {
        IOSET1 = rows;
        IOCLR1 = 1UL << row_pin[row];
        /* Delay for keypad signals to settle. */
        { volatile unsigned int d; for(d=0; d<80; d++) { } }
        for(col=0; col<4; col++)
        {
            if(((IOPIN1 >> (C0+col)) & 1UL) == 0UL)
            {
                if(found != 0) { found = 0; goto done; } /* multiple keys */
                found = LUT[row][col];
            }
        }
    }
done:
    IOSET1 = rows;
    return found;
}
char keypad_poll(void)
{
    char key;
    unsigned long now = millis();
    if((unsigned long)(now-last_scan_time) < 10UL) return 0;
    last_scan_time=now;
    key=key_val();
    if(key != previous_key) { previous_key=key; key_change_time=now; }
    if((unsigned long)(now-key_change_time) < 30UL) return 0;
    if(key != stable_key) { stable_key=key; return key; }
    return 0;
}
