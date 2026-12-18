#include "adc.h"

void adc_init(void)
{
    // turn on clocks for adc0 and gpio port b
    SYSCTL_RCGCADC_R |= 0x01;
    SYSCTL_RCGCGPIO_R |= 0x02;

    // wait until both clocks are turned on
    timer_waitMillis(1);

    // pb4 as analog input
    GPIO_PORTB_DIR_R &= ~0x10;  // input
    GPIO_PORTB_AFSEL_R |= 0x10; // alternate function
    GPIO_PORTB_DEN_R &= ~0x10; // no digital
    GPIO_PORTB_AMSEL_R |= 0x10; // analog mode on

    // disable ss3 while configuring
    ADC0_ACTSS_R &= ~0x08;

    // ss3 triggered by software, 15-12 bits from software
    ADC0_EMUX_R &= ~0xF000;

    // ss3 reads channel ain10
    ADC0_SSMUX3_R = 10;

    // one sample sets raw int flag and ends sequence
    ADC0_SSCTL3_R = 0x06;

    // no real interrupts we just poll
    ADC0_IM_R &= ~0x08;

    // re enable ss3
    ADC0_ACTSS_R |= 0x08;
}

int adc_read(void)
{
    int result;

    // start a conversion on ss3
    ADC0_PSSI_R = 0x08;

    // wait for conversion to finish
    while ((ADC0_RIS_R & 0x08) == 0) {}

    // 12 bit result
    result = ADC0_SSFIFO3_R & 0xFFF;

    // clear the done flag
    ADC0_ISC_R = 0x08;

    return result;
}
