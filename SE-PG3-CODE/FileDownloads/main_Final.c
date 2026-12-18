#include <stdio.h>
#include <math.h>
#include "uart_extra_help.h"
#include "Timer.h"
#include "lcd.h"
#include "movement.h"
#include "adc.h" // our adc for ir
#include "ping.h" // our ping
#include "servo.h" // our servo
#include "simplemission.h" // new header for functions



volatile char uart_data; 
volatile char flag;

static void handle_key(char key) // one command from  the gui
{
    if (key == 't') { // switch modes any time, was not used in final project demo
        toggle_mode();
        return;
    }

    if (autoMode) { // auto only listens for h, was not used in final project demo
        if (key == 'h') {
            auto_h();
        } else {
            uart_sendStr("\r\nauto mode use h or t\r\n");
        }
        return;
    }

    if (key == 'm') { // live scan
        scan_field();
        analyze();
    }
    // object picking was from earlier labs, not used in final project demo
    if (key >= '1' && key <= '8') { // pick object
        if (key - '1' < numObjects) { // valid number
            turn_to(key - '1');
        } else {
            uart_sendStr("\r\nno such object scan first\r\n");
        }
    }

    if (key == 'w') { // drive forward
        if (selected >= 0) { // object picked take a fraction step
            drive_step();
        } else { // nothing picked fixed step
            drive(1);// the manual drive here is what is used 
        }
    }

    if (key == 's') { // drive back
        drive(0);
    }

    if (key == 'a') { // turn left
        manual_turn(1);
    }

    if (key == 'd') { // turn right
        manual_turn(0);
    }
    if (key == 'f') { //defines driver chose that we are finished/in destination
        uart_sendStr("\r\nFINISH REACHED");
        lcd_printf("FINISH REACHED");
        finish_beeps();
    }
}


int main(void)
{
    currentAngle = 90;
    currentYDist = 0.0;
    char key;

    timer_init();
    lcd_init();

    uart_init(115200); // our uart instead of cyBot_uart

    adc_init(); // our ir
    ping_init(); // our ping
    servo_init(); // our servo calibration is in servo.h

    sensor_data = oi_alloc();
    oi_init(sensor_data);

    servo_move(90); // face forward to start
    lcd_printf("servo and ping ready");

    uart_sendStr("\r\nlab final \r\n");
    autoMode = 1; // toggle_mode flips it so we start in manual
    toggle_mode();

    while (1) {
        key = uart_receive(); //gets key from GUI
        if (key == 0) {
            continue;
        }

        handle_key(key); //does action for that key 
        
        uart_sendStr("Current Angle:\r\n"); 
        char  message[20];
        sprintf(message, "%f\r\n", currentAngle);
        uart_sendStr(message); //sends the current angle to the GUI for the driver

        uart_sendStr("Current Y Dist:\r\n");
        sprintf(message, "%f\r\n", currentYDist);
        uart_sendStr(message); //sends the current forward distance traveled for the driver to the GUI

        uart_sendStr("done\r\n"); // gui stops reading here
    }
}
