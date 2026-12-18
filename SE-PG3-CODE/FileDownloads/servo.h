#ifndef SERVO_H_
#define SERVO_H_

// pwm period in timer ticks at 16 mhz
#define SERVO_PERIOD     240000  // 10 ms is 160000, trying with 15ms

// initially values to calibrate, gets replaced by used ones
//#define SERVO_MATCH_0    (SERVO_PERIOD - 16000)  // 1 ms high ideal 0 deg
//#define SERVO_MATCH_180  (SERVO_PERIOD - 32000)  // 2 ms high ideal 180 deg

#define SERVO_MATCH_0 232694
#define SERVO_MATCH_180 204012 // for bot 9

// 1 lets buttons go past the 0 and 180 values above so you can find the real ends
// set to 0 after calibrating so it stays inside 0 to 180
#define SERVO_CAL_MODE   0

void servo_init(void);
int servo_move(float degrees);
int servo_step(float degrees);
void servo_set_match(unsigned int match);
unsigned int servo_get_match(void);
float servo_get_degrees(void);

#endif /* SERVO_H_ */
