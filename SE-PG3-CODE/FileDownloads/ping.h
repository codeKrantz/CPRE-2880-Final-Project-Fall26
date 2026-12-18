#ifndef PING_H_
#define PING_H_

#include <stdint.h>

extern volatile unsigned int overflow_count;   // running count of timer wraps

void ping_init(void);
void ping_send_pulse(void);
int ping_read(void);              // echo pulse width in clock cycles or -1 on timeout
void TIMER3B_Handler(void);

#endif
