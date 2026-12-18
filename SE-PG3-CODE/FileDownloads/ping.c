#include <stdint.h>
#include "Timer.h"
#include "ping.h"

#define TIMER_MAX 0x01000000u   // 24 bit counter period = 2^24 ticks

// isr state
volatile enum { LOW, HIGH, DONE } state; // this is 0, 1 ,2
volatile unsigned int rising_time;
volatile unsigned int falling_time;
volatile unsigned int overflow_count = 0; // running count of timer wraps

// read full 24 bit capture value
// tbr bits 23:16 already hold the captured prescaler
static unsigned int read_capture(void)
{
    return TIMER3_TBR_R & 0x00FFFFFF; //stores the counter value  when an interrupt occurs
}

void ping_init(void)
{
    // gpio port b
    SYSCTL_RCGCGPIO_R |= 0x02;  // clock port b
    timer_waitMillis(1);  // wait for port ready

    GPIO_PORTB_DEN_R |= 0x08; // pb3 digital
    GPIO_PORTB_PDR_R |= 0x08; // pb3 pull down so line idles low
    GPIO_PORTB_PCTL_R &= ~0x0000F000; // clear pb3 pctl field
    GPIO_PORTB_PCTL_R |= 0x00007000;   // pb3 alt func 7 is t3ccp1
    GPIO_PORTB_AFSEL_R &= ~0x08; // start as gpio
    GPIO_PORTB_DIR_R &= ~0x08; // start as input
    GPIO_PORTB_DATA_R &= ~0x08;  // data low

    // timer 3b
    SYSCTL_RCGCTIMER_R |= 0x08; // clock timer3
    timer_waitMillis(1); //wait again

    TIMER3_CTL_R &= ~0x0100;  // tben off for setup
    TIMER3_CFG_R = 0x4;    // split 16 bit timer
    TIMER3_TBMR_R = 0x7;   // capture mode edge time count down
    TIMER3_CTL_R |= 0x0C00; // tbevent both edges
    TIMER3_TBPR_R = 0xFF;   // prescaler gives 24 bit
    TIMER3_TBILR_R = 0xFFFF;  // start value low 16 bits
    TIMER3_ICR_R = 0x0400;   // clear cbecint
    TIMER3_IMR_R |= 0x0400;  // enable cbeim

    // nvic timer3b is irq 36
    NVIC_EN1_R |= 0x10; // enable irq 36
    IntRegister(52, TIMER3B_Handler); // +16
    IntMasterEnable();

    TIMER3_CTL_R |= 0x0100; // tben on
}

void ping_send_pulse(void)
{
    TIMER3_IMR_R &= ~0x0400;  // mask capture interrupt

    GPIO_PORTB_AFSEL_R &= ~0x08;  // gpio mode
    GPIO_PORTB_DIR_R |= 0x08;// output

    GPIO_PORTB_DATA_R &= ~0x08; // low
    timer_waitMicros(5);  // settle low
    GPIO_PORTB_DATA_R |= 0x08; // high
    timer_waitMicros(7);// trigger width with margin over 5us
    GPIO_PORTB_DATA_R &= ~0x08; // low

    GPIO_PORTB_DIR_R &= ~0x08; // input so sensor can drive pin
    GPIO_PORTB_AFSEL_R |= 0x08;// timer capture mode

    TIMER3_ICR_R = 0x0400;// clear any stale capture flag
    TIMER3_IMR_R |= 0x0400;// unmask capture interrupt
}

int ping_read(void)
{
    unsigned int start;
    unsigned int width;

    state = LOW;
    ping_send_pulse();

    start = timer_getMillis();
    while (state != DONE)
    {
        if (timer_getMillis() - start > 50)   // no echo within 50 ms
        {
            return -1;
        }
    }

    // count down so rising is normally the bigger number
    if (falling_time > rising_time)
    {
        overflow_count++;  // counter wrapped past zero once
        width = rising_time + (TIMER_MAX - falling_time);
    }
    else
    {
        width = rising_time - falling_time;
    }

    return (int)width;
}

void TIMER3B_Handler(void)
{
    if (TIMER3_MIS_R & 0x0400)                // capture event on timer b
    {
        TIMER3_ICR_R = 0x0400;                // clear flag

        if (state == LOW)
        {
            rising_time = read_capture();
            state = HIGH;
        }
        else if (state == HIGH)
        {
            falling_time = read_capture();
            state = DONE;
        }
    }
}
