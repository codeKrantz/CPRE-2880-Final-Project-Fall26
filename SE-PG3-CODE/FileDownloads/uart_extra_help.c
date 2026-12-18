/*
*
*   uart_extra_help.c
* Description: This is file is meant for those that would like a little
*              extra help with formatting their code, and followig the Datasheet.
*/

#include "uart_extra_help.h"
#include "timer.h"
#define REPLACE_ME 0x00


void uart_init(int baud)
{
    SYSCTL_RCGCGPIO_R |= 0x02;  // enable clock GPIOB (page 340)
    SYSCTL_RCGCUART_R |= 0x02;  // enable clock UART1 (page 344)
    GPIO_PORTB_AFSEL_R |= 0x03;   // sets PB0 and PB1 as peripherals (page 671)
    GPIO_PORTB_PCTL_R  = (GPIO_PORTB_PCTL_R & 0xFFFFFF00) | 0x00000011;   // pmc0 and pmc1       (page 688)  also refer to page 650
    GPIO_PORTB_DEN_R   |= 0x03; // enables pb0 and pb1
    GPIO_PORTB_DIR_R   &= (~0x01 | 0x02);   // sets pb0 as output, pb1 as input

    //compute baud values [UART clock= 16 MHz] 
    double fbrd;
    int    ibrd;

    fbrd = 16000000.0 / (16.0 * baud);          
    ibrd = (int)fbrd;                           
    fbrd = (int)((fbrd - ibrd) * 64 + 0.5);    

    UART1_CTL_R &= ~0x01; // disable UART1 (page 918)
    UART1_IBRD_R = ibrd;    // write integer portion of BRD to IBRD
    UART1_FBRD_R = (int)fbrd;// write fractional portion of BRD to FBRD
    UART1_LCRH_R = 0x60;   // write serial communication parameters (page 916) * 8bit and no parity
    UART1_CC_R   = 0x0;     // use system clock as clock source (page 939) 
    UART1_CTL_R |= 0x301;    // enable UART1

}

void uart_sendChar(char data)
{
   while (UART1_FR_R & 0x20) {}
   UART1_DR_R = data;
   
}

char uart_receive(void)
{
 

    // if rx fifo is empty

    if(UART1_FR_R & 0x10) {
        return 0;
    }
    return (char)(UART1_DR_R & 0xFF); 
    // low 8 bits are the data
}

void uart_sendStr(const char *data)
{
    while (*data != '\0') {
        uart_sendChar(*data);
        data++;
    }
	
}

// _PART3


void uart_interrupt_init()
{
    // Enable interrupts for receiving bytes through UART1
    UART1_IM_R |= 0x10; //this is RXIM

    // Find the NVIC enable register and bit responsible for UART1 in table 2-9
    // Note: NVIC register descriptions are found in chapter 3.4
    NVIC_EN0_R |= 0x40; //bit 6 of EN0 is uart1

    // Find the vector number of UART1 in table 2-9 ! UART1 is 22 from vector number page 104
    IntRegister(INT_UART1, uart_interrupt_handler); //give the microcontroller the address of our interrupt handler - page 104 22 is the vector number

}

void uart_interrupt_handler()
{
// STEP1: Check the Masked Interrup Status

//STEP2:  Copy the data 

//STEP3:  Clear the interrupt
    if (UART1_MIS_R  & 0x10) {
        uart_data = UART1_DR_R & 0xFF;
        flag = 1;
        UART1_ICR_R = 0x10;
    }

}
