#include <FileDownloads/movement.h>
#include "open_interface.h"
#include "uart_extra_help.h"
#include <math.h>

#define FORWARD_SPEED 150
#define TURN_SPEED 75
#define DEG_TO_RAD ((float)M_PI / 180.0f)

float currentAngle = 90;
float currentYDist = 0;

int move_forward(oi_t *sensor, int millimeters)
{ // function to move forward that stops once the specified mm amount is met
    double distance_traveled = 0.0;

    oi_setWheels(FORWARD_SPEED, FORWARD_SPEED);

    while (distance_traveled < millimeters)
    {
        oi_update(sensor);

        distance_traveled += sensor->distance;
        currentYDist += sensor->distance * sinf(currentAngle * DEG_TO_RAD); //the Y distance traveled uses sin
        //stop if bumper is hit and tell which 
        if (sensor->bumpLeft)
        {
            uart_sendStr("\r\nLEFT BUMPER HIT");
            break;
        }
        else if (sensor->bumpRight)
        {
            uart_sendStr("\r\nRIGHT BUMPER HIT");
            break;
        }
        //cliff sensor stop and send string
        if (sensor->cliffFrontLeft || sensor->cliffFrontRight)
        {
            three_beeps();
            uart_sendStr("\r\CENTER HOLE HIT");
            break;
        }
        else if (sensor->cliffLeft)
        {
            three_beeps();
            uart_sendStr("\r\LEFT HOLE HIT");
            break;
        }
        else if (sensor->cliffRight)
        {
            three_beeps();
            uart_sendStr("\r\RIGHT HOLE HIT");
            break;
        }
        //boundary sensor stop and send string of which
        if (sensor->cliffFrontLeftSignal > 2600
                || sensor->cliffFrontRightSignal > 2600)
        {
            two_beeps();
            uart_sendStr("\r\nCENTER BOUNDARY HIT");
            break;
        }
        if (sensor->cliffLeftSignal > 2600)
        {
            two_beeps();
            uart_sendStr("\r\nLEFT BOUNDARY HIT");
            break;
        }
        if (sensor->cliffRightSignal > 2600)
        {
            two_beeps();
            uart_sendStr("\r\nRIGHT BOUNDARY HIT");
            break;
        }

    }

    oi_setWheels(0, 0);

    return (int) distance_traveled;
}

void turn_clockwise(oi_t *sensor, int degrees)
{ // function to turn the robot clockwise by specified number of degrees
    double angle_turned = 0.0;

    oi_setWheels(-TURN_SPEED, TURN_SPEED);

    while (angle_turned < degrees)
    {
        oi_update(sensor);
        angle_turned += -(sensor->angle);
        currentAngle += (sensor->angle);
    }
    if (currentAngle < 0) //fix current angle to be between 0 and 360
    {
        currentAngle += 360;
    }

    oi_setWheels(0, 0);
}

void move_backward(oi_t *sensor, int millimeters)
{ //function to move backwards by amount
    double distance_traveled = 0.0;

    oi_setWheels(-FORWARD_SPEED, -FORWARD_SPEED);

    while (distance_traveled < millimeters)
    {
        oi_update(sensor);
        distance_traveled += -(sensor->distance);
        currentYDist += sensor->distance * sinf(currentAngle * DEG_TO_RAD); //the Y distance traveled uses sin
    }

    oi_setWheels(0, 0);
}

void turn_counterclockwise(oi_t *sensor, int degrees) //function to turn counterclockwise by a degree amount
{
    double angle_turned = 0.0;

    oi_setWheels(TURN_SPEED, -TURN_SPEED);

    //gives positive angle
    while (angle_turned < degrees)
    {
        oi_update(sensor);
        angle_turned += sensor->angle;
        currentAngle += sensor->angle;
    }
    if (currentAngle > 360) //fix the current angle too be between 0 and 360
    {
        currentAngle -= 360;
    }

    oi_setWheels(0, 0);
}
void two_beeps(void) //plays the the sound for hitting boundary
{
    unsigned char notes[] = { 84, 0, 84 };
    unsigned char durations[] = { 16, 32, 16 };

    oi_loadSong(0, 3, notes, durations);
    oi_play_song(0);

}
void three_beeps(void) //plays sound for hitting a hole
{
    unsigned char notes[] = { 102, 102, 102 };
    unsigned char durations[] = { 16, 16, 16 };

    oi_loadSong(0, 3, notes, durations);
    oi_play_song(0);

}
void finish_beeps(void) //song that plays when driver decides they are in finish box
{
    unsigned char notes[] = { 50, 55, 60, 65, 70, 75, 80, 85, 90, 95 };
    unsigned char durations[] = { 32, 32, 32, 32, 32, 32, 32, 32, 32, 32 };

    oi_loadSong(0, 10, notes, durations);
    oi_play_song(0);

}
