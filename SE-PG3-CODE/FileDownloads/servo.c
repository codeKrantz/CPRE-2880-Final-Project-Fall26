#include "servo.h"
#include "Timer.h"
#include <inc/tm4c123gh6pm.h>

#define PERIOD_TICKS  SERVO_PERIOD
#define MS_PER_DEG  4
#define SETTLE_MS  50

// limits on the match value
// bigger match means shorter pulse means closer to 0 deg
#if SERVO_CAL_MODE

#define MATCH_LIMIT_HI  (SERVO_PERIOD - 4000)   // 0.5 ms pulse
#define MATCH_LIMIT_LO  (SERVO_PERIOD - 40000)  // 2.5 ms pulse
#else
#define MATCH_LIMIT_HI  SERVO_MATCH_0
#define MATCH_LIMIT_LO  SERVO_MATCH_180
#endif

static unsigned int current_match;
static int position_known = 0; // unknown until first move finishes

// match counts per degree from calibration, this depends on the calibration scale of values we get
static float counts_per_deg(void)
{
    return (SERVO_MATCH_0 - SERVO_MATCH_180) / 180.0f;
}

// wait long enough this depends on how big the angle move is
static void wait_for_move(unsigned int old_match, unsigned int new_match)
{
    float dist;

    if (!position_known) {
        dist = 180; // unknown start so assume long travel
    } else {
        int diff = (int)new_match - (int)old_match;
        if (diff < 0) diff = -diff;
        dist = diff / counts_per_deg();
    }

    timer_waitMillis((unsigned int)(dist * MS_PER_DEG) + SETTLE_MS);
    position_known = 1;
}

void servo_init(void)
{
    // clocks for port b and timer1
    SYSCTL_RCGCGPIO_R |= 0x02;
    SYSCTL_RCGCTIMER_R |= 0x02;
    timer_waitMillis(1);

    // pb5 as t1ccp1 output
    GPIO_PORTB_AFSEL_R |= 0x20;
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x00F00000) | 0x00700000;
    GPIO_PORTB_DEN_R |= 0x20;
    GPIO_PORTB_DIR_R |= 0x20;

    // disable timer b while configuring
    TIMER1_CTL_R &= ~0x0100;

    // 16 bit mode with prescaler as upper 8 bits
    TIMER1_CFG_R = 0x4;

    // pwm mode edge count periodic count down
    TIMER1_TBMR_R = 0x0A;

    // output not inverted
    TIMER1_CTL_R &= ~0x4000;

    // period start value
    TIMER1_TBPR_R = PERIOD_TICKS >> 16;
    TIMER1_TBILR_R = PERIOD_TICKS & 0xFFFF;

    // start near middle so first move is not a full sweep
    servo_set_match((SERVO_MATCH_0 + SERVO_MATCH_180) / 2);

    // enable timer b
    TIMER1_CTL_R |= 0x0100;
}

void servo_set_match(unsigned int match)
{
    // keep inside limits
    if (match > MATCH_LIMIT_HI) match = MATCH_LIMIT_HI;
    if (match < MATCH_LIMIT_LO) match = MATCH_LIMIT_LO;

    // upper 8 bits in prescale match lower 16 in match
    TIMER1_TBPMR_R = match >> 16;
    TIMER1_TBMATCHR_R = match & 0xFFFF;

    current_match = match;
}

unsigned int servo_get_match(void)
{
    return current_match;
}

float servo_get_degrees(void)
{
    return (SERVO_MATCH_0 - (float)current_match) / counts_per_deg();
}

int servo_move(float degrees)
{
    // stay inside 0 to 180
    if (degrees < 0) degrees = 0;
    if (degrees > 180) degrees = 180;

    //y = b - mx
    float f = SERVO_MATCH_0 - counts_per_deg() * degrees;

    unsigned int old_match = current_match;
    servo_set_match((unsigned int)(f + 0.5f)); // rounds
    wait_for_move(old_match, current_match);

    return 1; // servo has reached 
}

int servo_step(float degrees)
{
    // positive steps toward 180 so match goes down
    float f = (float)current_match - counts_per_deg() * degrees;

    unsigned int old_match = current_match;
    servo_set_match((unsigned int)(f + 0.5f));
    wait_for_move(old_match, current_match);

    return 1; // servo has reached position
}
