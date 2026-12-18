

#ifndef SIMPLEMISSION_H_
#define SIMPLEMISSION_H_

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "servo.h" // our servo instead of the scan library
#include "ping.h" // our ping instead of the scan library
#include "uart_extra_help.h"
#include "Timer.h"
#include "lcd.h"
#include "movement.h"
#include "adc.h" // our adc instead of the scan library ir

#define NUM_READINGS 91 //scans
#define ANGLE_STEP 2 //degrees for each scan
#define NON_OBJECT_CM 350.0f // background marker
#define IR_CUTOFF_CM 80.0f // ir past this is junk matches the bot
#define EDGE_SKIP 2 //edge of a scan doesnt get counted as an object
#define MIN_RUN 2 // keep low so thin posts survive
#define IR_JUMP_CM 14.0f // ir is noisier than ping so bigger jump
#define MIN_WIDTH_DEG 4 // at least 3 readings wide
#define MAX_OBJECTS 8 //max objects in a scan not used in final project demo
#define PI 3.14159265f
#define MAX_TRUST_CM 60.0f // widths past this are unreliable
#define MAX_GAP 1 // only fill 1 reading gaps objects are closer now
#define PING_IR_TOL_CM 14.0f // ping this far off ir means the object is not real

// none of these used in final project demo
#define SENSOR_OFFSET_CM 14.5f // roughmeasure center to servo
#define BOT_RADIUS_CM 17.0f //  roughmeasure center to bumper
#define STOP_GAP_CM 3.0f
#define STEP_FRACTION 0.33f
#define MAX_STEP_CM 20.0f
#define FINAL_STEP_CM 10.0f
#define MANUAL_TURN_DEG 15
#define DRIVE_STEP_MM 100 // w with no object picked or s

#define FIT_A 2475494.63f // lab 9 fit from our own adc from bot 24
#define FIT_B -1.57171f
//#define FIT_A 12255.87f // lab 9 fit from our own adc from bot 6
//#define FIT_B -0.65f

#define IR_SAMPLES 16 // adc reads averaged per angle
#define IR_GAP_MS 1 // wait between adc reads
#define CM_PER_TICK 0.0010719f // 34300 cm per s over 2 for round trip over 16 mhz
#define PING_GAP_MS 20 // let old echoes wait before the next ping

// none of these used in final project demo
#define GOAL_MIN_CM 8.0f // stop window for the ping distance to the object
#define GOAL_MAX_CM 13.0f //max dist to be close enough
#define GOAL_MID_CM 10.5f // aim for the middle of the window
#define AUTO_FULL_CM 20.0f // closer than this drive the rest in one go
#define AUTO_FRACTION 0.48f // farther than that drive part of it then rescan
#define AUTO_MAX_STEP_CM 30.0f //max 30 cm
#define MAX_AUTO_STEPS 15 // part 2 gives up instead of looping forever

typedef struct {
    int startAngle; // from ir
    int endAngle; // from ir
    int centerAngle;
    int radialWidth;
    float irDist; // avg ir across the object
    float pingDist; // ping at mid angle
    float dist; // distance actually used
    float linearWidth;
    int atEdge;
    int tooFar;
    int pingBad; // ping disagreed with ir so skip it
} object_t;

// globals defined in simplemission.c
extern int ir_raw_array[NUM_READINGS]; // averaged raw adc
extern float ir_cm_array[NUM_READINGS]; // calibrated ir per angle
extern float ir_clean_array[NUM_READINGS]; // cleaned ir used for edges
extern float ping_sweep_array[NUM_READINGS]; // ping during sweep display only
extern object_t objects[MAX_OBJECTS];
extern int numObjects;
extern char buf[100];

extern oi_t *sensor_data;
extern int selected;
extern float selectedGap;
extern int autoMode; // 0 manual 1 auto
extern int havePlan; // a move is waiting for the next h
extern float planTurn; // plus is right
extern float planDrive; // plus forward minus back
extern int bumpStop; // bumped in auto waiting for manual

// scan processing
float ir_to_cm(int raw); // power fit from excel
void clean_data(void); // noisy ir to usable ir
void find_objects(void); // edges from ir
float ping_at(int angle); // median of 3 pings at one angle
void measure_objects(void); // second pass ping at each mid angle
void drop_ghosts(void); // remove ghosts so object numbers are real objects
int smallest_radial(void); // min radial width
int smallest_linear(void); // min linear width
void print_scan(void); // angle ir ping table
void print_objects(void); // print objects
void process_scan(void); // clean find ping print
void nav_for(int k, float *turnDeg, float *gapCm); // turn and gap from center

// sensors and driving
int ir_read_avg(void); // average of IR_SAMPLES adc reads
float ping_cm(void); // one ping converted to cm
void scan_at(int angle, int *irRaw, float *pingCm); // move servo then read ir and ping
void point_servo(int angle); // move servo
void scan_field(void); // sweep averaging ir at each angle
void print_nav(void); // how to reach each object
void turn_to(int k); // face chosen object
const char *bump_side(void); // which bumper is pressed
void drive_step(void); // drive a fraction toward chosen object
void drive(int forward); // one fixed manual step
void manual_turn(int left); // turn by hand before a scan
void analyze(void); // manual scan picks and points
void auto_run(void); // part 2 scan pick drive repeat
void auto_plan(void); // scan pick smallest and work out the next move
int auto_execute(void); // do the planned move returns 1 if a bumper hit
void auto_h(void); // one h press in auto mode
void toggle_mode(void); // t key

#endif 
