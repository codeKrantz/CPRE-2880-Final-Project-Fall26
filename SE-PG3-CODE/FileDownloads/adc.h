#ifndef ADC_H_
#define ADC_H_

#include <stdint.h>
#include <inc/tm4c123gh6pm.h>

// set up adc0 ss3 to sample ain10 on pb4
void adc_init(void);

// take one sample and return the 12 bit result 0 to 4095
int adc_read(void);

#endif
