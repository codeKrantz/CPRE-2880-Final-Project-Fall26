
//NOTE: some of these functions were used in the simple mission labs but not in the final project demo, and I try to note which
// anything to do with auto mode was not used for final project demo

#include "simplemission.h"


int ir_raw_array[NUM_READINGS]; // averaged raw adc
float ir_cm_array[NUM_READINGS]; // calibrated ir per angle
float ir_clean_array[NUM_READINGS]; // cleaned ir used for edges
float ping_sweep_array[NUM_READINGS]; // ping during sweep display only
object_t objects[MAX_OBJECTS];
int numObjects = 0;
char buf[100];

oi_t *sensor_data;
int selected = -1;
float selectedGap = 0.0f;
int autoMode = 0; // 0 manual 1 auto
int havePlan = 0; // a move is waiting for the next h
float planTurn = 0.0f; // plus is right
float planDrive = 0.0f; // plus forward minus back
int bumpStop = 0; // bumped in auto waiting for manual


static int angle_of(int i) { return i * ANGLE_STEP; } // index to angle

static int is_obj(float d) { return d < IR_CUTOFF_CM; } // object reading

float ir_to_cm(int raw) // power fit from excel
{
    if (raw < 1) { // pow of 0 blows up
        return NON_OBJECT_CM;
    }
    return FIT_A * powf((float)raw, FIT_B); // equation is from y = a * x^b
}

static float median3(float a, float b, float c) // middle of three
{
    if ((a <= b && b <= c) || (c <= b && b <= a)) { // b middle
        return b;
    }
    if ((b <= a && a <= c) || (c <= a && a <= b)) { // a middle
        return a;
    }
    return c;
}


int ir_read_avg(void) // average of IR_SAMPLES adc reads
{
    int j;
    long sum = 0;

    for (j = 0; j < IR_SAMPLES; j++) { // ir is noisy so average
        sum += adc_read();
        timer_waitMillis(IR_GAP_MS);
    }
    return sum / IR_SAMPLES;
}

float ping_cm(void) // one ping converted to cm
{
    int ticks = ping_read();

    timer_waitMillis(PING_GAP_MS); // spacing so the next ping does not hear this echo
    if (ticks < 0) { // no echo came back
        return NON_OBJECT_CM;
    }
    return ticks * CM_PER_TICK;
}

void scan_at(int angle, int *irRaw, float *pingCm) // move servo then read ir and ping at an angle
{
    servo_move(angle); // returns once the servo should be there

    timer_waitMillis(50);

    *irRaw = ir_read_avg();
    *pingCm = ping_cm();
}

void point_servo(int angle) // move servo
{
    servo_move(angle);
}

void scan_field(void) // sweep averaging ir at each angle
{
    int i;

    uart_sendStr("\r\nscanning");

    servo_move(0); // get to 0 first servo_move waits long enough

    for (i = 0; i < NUM_READINGS; i++) { // each angle
        if (i % 5 == 0) { // dot every 10 deg so it does not look frozen
            uart_sendChar('.');
        }
        scan_at(angle_of(i), &ir_raw_array[i], &ping_sweep_array[i]); // our servo ir and ping
        ir_cm_array[i] = ir_to_cm(ir_raw_array[i]);
    }
}


void clean_data(void) // noisy ir to usable ir
{
    int i;
    int j;
    int k;
    int runStart;
    float prev;
    float cur;

    for (i = 0; i < NUM_READINGS; i++) { // copy and classify
        if (i < EDGE_SKIP || i >= NUM_READINGS - EDGE_SKIP || !is_obj(ir_cm_array[i])) { // fix it to edge or  too farcm
            ir_clean_array[i] = NON_OBJECT_CM;
        } else {
            ir_clean_array[i] = ir_cm_array[i]; //keep the value
        }
    }

    for (i = 1; i < NUM_READINGS - 1; i++) { // fill dropouts, single values that are off
        if (!is_obj(ir_clean_array[i]) && is_obj(ir_clean_array[i - 1])) { // gap starts
            j = i;
            while (j < NUM_READINGS && !is_obj(ir_clean_array[j]) && j - i < MAX_GAP) { // find where the gap ends
                j++;
            }
            if (j < NUM_READINGS && is_obj(ir_clean_array[j]) && fabsf(ir_clean_array[i - 1] - ir_clean_array[j]) <= IR_JUMP_CM) { // short gap same object
                for (k = i; k < j; k++) { // fill gap
                    ir_clean_array[k] = (ir_clean_array[i - 1] + ir_clean_array[j]) / 2.0f;
                }
            }
        }
    }

    i = 0;
    while (i < NUM_READINGS) { // erase runs that are too short to be an object
        if (!is_obj(ir_clean_array[i])) { // skip background
            i++;
            continue;
        }
        runStart = i;
        while (i < NUM_READINGS && is_obj(ir_clean_array[i])) { // walk to the end of the run
            i++;
        }
        if (i - runStart < MIN_RUN) { // too short
            for (j = runStart; j < i; j++) { // erase speck
                ir_clean_array[j] = NON_OBJECT_CM;
            }
        }
    }

    prev = ir_clean_array[0];
    for (i = 1; i < NUM_READINGS - 1; i++) { // smooth objects
        cur = ir_clean_array[i];
        if (is_obj(prev) && is_obj(cur) && is_obj(ir_clean_array[i + 1])) { // inside object
            ir_clean_array[i] = median3(prev, cur, ir_clean_array[i + 1]);
        }
        prev = cur; // compare to the unsmoothed value next time
    }
}

static void close_object(int start, int end, float distSum, int count) // save edges only
{
    object_t *o;

    if (end - start < MIN_WIDTH_DEG) return; // skip glitch
    if (numObjects >= MAX_OBJECTS) return; // array full

    o = &objects[numObjects++]; // next open slot
    o->startAngle = start;
    o->endAngle = end;
    o->radialWidth = end - start;
    o->centerAngle = (start + end) / 2;
    o->irDist = distSum / count; // rough distance until ping measures it
    o->atEdge = (start <= angle_of(EDGE_SKIP) || end >= angle_of(NUM_READINGS - 1 - EDGE_SKIP));
}

void find_objects(void) // edges from ir
{
    int i;
    int inObject = 0;
    int start = 0;
    float distSum = 0.0f;
    int count = 0;

    numObjects = 0;

    for (i = 0; i < NUM_READINGS; i++) { // each reading
        float d = ir_clean_array[i];
        int isObj = is_obj(d);

        if (inObject && (!isObj || fabsf(d - ir_clean_array[i - 1]) > IR_JUMP_CM)) { // object ends
            close_object(start, angle_of(i - 1), distSum, count);
            inObject = 0;
        }

        if (isObj && !inObject) { // object starts
            inObject = 1;
            start = angle_of(i);
            distSum = 0.0f;
            count = 0;
        }

        if (inObject) { // add distance
            distSum += d;
            count++;
        }
    }

    if (inObject) { // object at end
        close_object(start, angle_of(NUM_READINGS - 1), distSum, count);
    }
}

float ping_at(int angle) // median of 3 pings at one angle
{
    float a;
    float b;
    float c;

    servo_move(angle); // waits for the servo to get there
    a = ping_cm(); // three pings
    b = ping_cm();
    c = ping_cm();

    return median3(a, b, c); // tosses one outlier
}


void measure_objects(void) // second pass ping at each mid angle
{
    int k;
    object_t *o;
    float thetaRad;

    for (k = 0; k < numObjects; k++) { // each object
        o = &objects[k];
        o->pingDist = ping_at(o->centerAngle);

        if (fabsf(o->pingDist - o->irDist) > PING_IR_TOL_CM) { // ir ghost or edge tail
            o->pingBad = 1;
            o->dist = o->irDist; // only for printing
        } else {
            o->pingBad = 0;
            o->dist = o->pingDist; // ping is the better distance
        }

        o->tooFar = (o->dist > MAX_TRUST_CM); // too far to trust the width
        thetaRad = o->radialWidth * PI / 180.0f; // deg to rad
        o->linearWidth = 2.0f * o->dist * sinf(thetaRad / 2.0f); // isosceles third side
    }
}

void drop_ghosts(void) // remove ghost objects so object numbers are real objects ( objs that have ping and IR dist far apart)
{
    int k;
    int n = 0;
    char line[80];

    for (k = 0; k < numObjects; k++) { // each object
        if (objects[k].pingBad) { // tell us what got dropped
            sprintf(line, "skipped ghost at %d deg ir %.1f ping %.1f\r\n", objects[k].centerAngle, objects[k].irDist, objects[k].pingDist);
            uart_sendStr(line);
        } else { // keep it
            objects[n++] = objects[k];
        }
    }
    numObjects = n; // only real objects left
}

int smallest_radial(void) // min radial width of obj
{
    int i;
    int best = -1;

    for (i = 0; i < numObjects; i++) { // each object
        if (objects[i].atEdge || objects[i].tooFar || objects[i].pingBad) { // cut off far or ghost
            continue;
        }
        if (best < 0 || objects[i].radialWidth < objects[best].radialWidth) { // new min
            best = i;
        }
    }
    return best; // -1 if nothing usable
}

int smallest_linear(void) // min linear width of obj
{
    int i;
    int best = -1;

    for (i = 0; i < numObjects; i++) { // each object
        if (objects[i].atEdge || objects[i].tooFar || objects[i].pingBad) { // cut off far or ghost
            continue;
        }
        if (best < 0 || objects[i].linearWidth < objects[best].linearWidth) { // new min
            best = i;
        }
    }
    return best; // -1 if nothing usable
}


void print_scan(void) // angle ir ping table gets printed here
{
    int i;

    uart_sendStr("\r\nDegrees\tIRraw\tIR(cm)\tIRclean(cm)\tPing(cm)\r\n"); // header the plot script looks for
    for (i = 0; i < NUM_READINGS; i++) { // each reading
        sprintf(buf, "%d\t%d\t%.1f\t%.1f\t\t%.1f\r\n", angle_of(i), ir_raw_array[i], ir_cm_array[i],ir_clean_array[i], ping_sweep_array[i]);
        uart_sendStr(buf);
    }
}


void print_objects(void) // print objects and the data
{
    int i;

    uart_sendStr("\r\nObj\tStart\tEnd\tMid\tRadial\tIR\tPing\tWidth\tNote\r\n"); // object table header
    for (i = 0; i < numObjects; i++) { // each object
        sprintf(buf, "%d\t%d\t%d\t%d\t%d\t%.1f\t%.1f\t%.2f\t%s\r\n", i + 1,
                objects[i].startAngle, objects[i].endAngle, objects[i].centerAngle, objects[i].radialWidth,
                objects[i].irDist, objects[i].pingDist, objects[i].linearWidth,
                objects[i].atEdge ? "edge" : (objects[i].tooFar ? "far" : ""));
        uart_sendStr(buf);
    }
}

void process_scan(void) // clean find ping print
{
    clean_data();
    find_objects(); // edges from ir
    measure_objects(); // distance from ping
    drop_ghosts(); // ping says nothing is there
    print_scan(); // both tables after every scan
    print_objects();
}

void nav_for(int k, float *turnDeg, float *gapCm) // turn and gap from center, not used in final prject demo
{
    float th = objects[k].centerAngle * PI / 180.0f;
    float x = objects[k].dist * cosf(th); // object face with the bot center at 0 0
    float y = objects[k].dist * sinf(th) + SENSOR_OFFSET_CM;

    *turnDeg = atan2f(x, y) * 180.0f / PI; // plus is right
    *gapCm = sqrtf(x * x + y * y) - BOT_RADIUS_CM - STOP_GAP_CM; // bumper to object minus stop gap
}


void print_nav(void) // how to reach each object, not used in final prject demo
{
    int k;
    float t;
    float g;

    uart_sendStr("\r\nObject#\tTurn\t\tGap(cm)\r\n");
    for (k = 0; k < numObjects; k++) { // each object
        nav_for(k, &t, &g); // turn and gap for this one
        sprintf(buf, "%d\t%s %d\t%.1f\r\n", k + 1, t >= 0 ? "right" : "left", (int)(fabsf(t) + 0.5f), g);
        uart_sendStr(buf);
    }
    uart_sendStr("press 1 to 8 to turn to an object\r\n");
}

void turn_to(int k) // face chosen object, not used in final prject demo
{
    float t;
    float g;
    int deg;

    nav_for(k, &t, &g);
    deg = (int)(fabsf(t) + 0.5f); // whole degrees

    if (deg > 0 && t >= 0) { // object on right
        turn_clockwise(sensor_data, deg);
    }
    if (deg > 0 && t < 0) { // object on left
        turn_counterclockwise(sensor_data, deg);
    }

    selected = k; // w now steps toward it
    selectedGap = g;
    sprintf(buf, "\r\nturned %s %d deg to object %d  gap %.1f cm\r\npress w to drive\r\n", t >= 0 ? "right" : "left", deg, k + 1, g);
    uart_sendStr(buf);
    lcd_printf("Facing obj %d\nGap %.1f cm", k + 1, g);
}

const char *bump_side(void) // which bumper is pressed, not used in final prject demo
{
    if (sensor_data->bumpLeft && sensor_data->bumpRight) return "both bumpers";
    if (sensor_data->bumpLeft) return "left bumper";
    if (sensor_data->bumpRight) return "right bumper";
    return "no bumper";
}

void drive_step(void) // drive a fraction toward chosen object, not used in final prject demo
{
    float drive;
    int mm;
    int moved;

    if (selectedGap <= 0.0f) { // already close
        uart_sendStr("\r\nalready within stop gap\r\n");
        return;
    }

    drive = selectedGap;
    if (selectedGap > FINAL_STEP_CM) { // big gap take a step
        drive = selectedGap * STEP_FRACTION;
    }
    if (drive > MAX_STEP_CM) { // never drive too far at once
        drive = MAX_STEP_CM;
    }

    mm = (int)(drive * 10.0f + 0.5f); // cm to mm
    moved = move_forward(sensor_data, mm);

    sprintf(buf, "\r\ndrove %.1f cm of %.1f cm planned\r\n", moved / 10.0f, drive);
    uart_sendStr(buf);
    if (sensor_data->bumpLeft || sensor_data->bumpRight) { // short object
        sprintf(buf, "stopped early hit with %s\r\n", bump_side());
        uart_sendStr(buf);
    }
    uart_sendStr("scan again with m\r\n");
    lcd_printf("Drove %.1f cm\nScan again", moved / 10.0f);

    selected = -1; // old scan is stale after moving
    numObjects = 0;
}

void drive(int forward) // one fixed manual step forward or back
{
    int moved;

    if (forward) { // 'w' with no object picked
        moved = move_forward(sensor_data, DRIVE_STEP_MM);
        sprintf(buf, "\r\nforward %.1f cm scan again with m\r\n", moved / 10.0f);
        uart_sendStr(buf);
        if (sensor_data->bumpLeft || sensor_data->bumpRight) { // short object
            sprintf(buf, "stopped early hit with %s\r\n", bump_side());
            uart_sendStr(buf);
        }
        lcd_printf("Forward %.1f cm\nScan again", moved / 10.0f);
    } else { // 's' key
        move_backward(sensor_data, DRIVE_STEP_MM);
        uart_sendStr("\r\nback 10 cm scan again with m\r\n");
        lcd_printf("Back 10 cm\nScan again");
    }

    selected = -1; // old scan is stale after moving
    numObjects = 0;
}

void manual_turn(int left) // turn by hand 
{
    if (left) { // 'a' key
        turn_counterclockwise(sensor_data, MANUAL_TURN_DEG);
    } else {
        turn_clockwise(sensor_data, MANUAL_TURN_DEG);
    }

    selected = -1; // old scan is stale after moving
    numObjects = 0;
    sprintf(buf, "\r\nturned %s %d deg scan again with m\r\n", left ? "left" : "right", MANUAL_TURN_DEG);
    uart_sendStr(buf);
    lcd_printf("Turned %s %d\nScan again", left ? "left" : "right", MANUAL_TURN_DEG);
}

void analyze(void) // manual scan picks and points to smalles obj
{
    int b;
    int c;

    process_scan();

    if (numObjects == 0) { // none found
        uart_sendStr("\r\nNo objects found - check IR_CUTOFF_CM.\r\n");
        lcd_printf("No objects found");
        return;
    }

    b = smallest_radial(); // both kinds of smallest
    c = smallest_linear();

    if (b < 0 || c < 0) { // nothing reliable
        uart_sendStr("\r\nno reliable object all at edge too far or ghosts drive closer\r\n");
        lcd_printf("No reliable obj\nDrive closer");
        print_nav();
        selected = -1;
        return;
    }

    sprintf(buf, "\r\nsmallest radial width: object %d (%d deg)\r\n", b + 1, objects[b].radialWidth);
    uart_sendStr(buf);

    sprintf(buf, "smallest linear width: object %d (%.2f cm)\r\n", c + 1, objects[c].linearWidth);
    uart_sendStr(buf);

    point_servo(objects[c].centerAngle); // show which one it picked

    sprintf(buf, "Pointing to object %d at %d deg\r\n", c + 1, objects[c].centerAngle);
    uart_sendStr(buf);
    lcd_printf("Obj %d @ %d deg\n%.2f cm wide", c + 1, objects[c].centerAngle, objects[c].linearWidth);

    print_nav(); // how to reach each one
    selected = -1;
}


void auto_run(void) // auto mode logic from earlyier labs,not used in final prject demo
{
    int step;
    int c;
    int deg;
    int mm;
    int moved;
    float th;
    float x;
    float y;
    float turn;
    float d;
    float ahead;
    float drive;

    uart_sendStr("\r\nautonomous run\r\n");

    for (step = 1; step <= MAX_AUTO_STEPS; step++) { // scan move repeat
        sprintf(buf, "\r\n===== auto step %d =====\r\n", step);
        uart_sendStr(buf);

        scan_field(); // fresh scan every step
        process_scan();

        c = smallest_linear();
        if (c < 0) { // nothing to go to
            uart_sendStr("\r\nno reliable object switch to manual\r\n");
            lcd_printf("Auto no target\nuse manual");
            return;
        }

        d = objects[c].dist; // ping distance to the target
        sprintf(buf, "\r\nsmallest object %d at %d deg %.2f cm wide %.1f cm away\r\n",
                c + 1, objects[c].centerAngle, objects[c].linearWidth, d);
        uart_sendStr(buf);

        if (d >= GOAL_MIN_CM && d <= GOAL_MAX_CM) { // in the window
            point_servo(objects[c].centerAngle);
            uart_sendStr("\r\narrived within 5 cm from the smallest object\r\n");
            lcd_printf("Arrived\n%.1f cm away", d);
            return;
        }

        if (d < GOAL_MIN_CM) { // too close back off a little
            move_backward(sensor_data, (int)((GOAL_MID_CM - d) * 10.0f + 0.5f));
            uart_sendStr("too close backed up\r\n");
            continue;
        }

        th = objects[c].centerAngle * PI / 180.0f; // object face in bot center frame
        x = d * cosf(th);
        y = d * sinf(th) + SENSOR_OFFSET_CM;
        turn = atan2f(x, y) * 180.0f / PI; // plus is right
        deg = (int)(fabsf(turn) + 0.5f);

        if (deg > 0 && turn >= 0) { // object on right
            turn_clockwise(sensor_data, deg);
        }
        if (deg > 0 && turn < 0) { // object on left
            turn_counterclockwise(sensor_data, deg);
        }

        ahead = sqrtf(x * x + y * y) - SENSOR_OFFSET_CM; // sensor to object once facing it
        drive = ahead - GOAL_MID_CM;
        if (drive > AUTO_FULL_CM) { // still far take a partial step
            drive = drive * AUTO_FRACTION;
            if (drive > AUTO_MAX_STEP_CM) drive = AUTO_MAX_STEP_CM;
        }

        mm = (int)(drive * 10.0f + 0.5f); // cm to mm
        moved = move_forward(sensor_data, mm);
        sprintf(buf, "turned %s %d deg drove %.1f of %.1f cm\r\n", turn >= 0 ? "right" : "left", deg, moved / 10.0f, drive);
        uart_sendStr(buf);
        lcd_printf("Auto step %d\nDrove %.1f cm", step, moved / 10.0f);

        if (sensor_data->bumpLeft || sensor_data->bumpRight) { // hit something
            move_backward(sensor_data, 100);
            uart_sendStr("bumper hit backed up 10 cm switch to manual\r\n");
            lcd_printf("Bumper hit\nuse manual");
            return;
        }
    }

    uart_sendStr("\r\nhit step limit switch to manual\r\n");
    lcd_printf("Step limit");
}

void auto_plan(void) // scan pick smallest obj and work out the next move, not used in final project demo
{
    int c;
    float th;
    float x;
    float y;
    float d;
    float ahead;

    havePlan = 0; // no plan until this scan gives one
    scan_field();
    process_scan();

    c = smallest_linear();
    if (c < 0) { // nothing to go to
        uart_sendStr("\r\nno reliable object press t for manual\r\n");
        lcd_printf("Auto no target\nt for manual");
        return;
    }

    d = objects[c].dist; // ping distance to the target
    sprintf(buf, "\r\nsmallest object %d at %d deg %.2f cm wide %.1f cm away\r\n",c + 1, objects[c].centerAngle, objects[c].linearWidth, d);
    uart_sendStr(buf);

    if (d >= GOAL_MIN_CM && d <= GOAL_MAX_CM) { // in the window
        point_servo(objects[c].centerAngle);
        uart_sendStr("\r\ngoal reached 8 to 13 cm from the smallest object\r\n");
        lcd_printf("Goal reached\n%.1f cm away", d);
        return;
    }

    if (d < GOAL_MIN_CM) { // too close plan a small back up
        planTurn = 0.0f;
        planDrive = -(GOAL_MID_CM - d);
    } else {
        th = objects[c].centerAngle * PI / 180.0f; // object face in bot center frame
        x = d * cosf(th);
        y = d * sinf(th) + SENSOR_OFFSET_CM;
        planTurn = atan2f(x, y) * 180.0f / PI; // plus is right

        ahead = sqrtf(x * x + y * y) - SENSOR_OFFSET_CM; // sensor to object once facing it
        planDrive = ahead - GOAL_MID_CM;
        if (planDrive > AUTO_FULL_CM) { // still far take a partial step
            planDrive = planDrive * AUTO_FRACTION;
            if (planDrive > AUTO_MAX_STEP_CM) planDrive = AUTO_MAX_STEP_CM;
        }
    }

    havePlan = 1; // next h does it
    if (planDrive < 0.0f) {
        sprintf(buf, "\r\nplan back up %.1f cm  press h to do it\r\n", -planDrive);
    } else {
        sprintf(buf, "\r\nplan turn %s %d deg then forward %.1f cm  press h to do it\r\n",
                planTurn >= 0 ? "right" : "left", (int)(fabsf(planTurn) + 0.5f), planDrive);
    }
    uart_sendStr(buf);
    lcd_printf("Plan %s %d %.1f cm\nh to go", planTurn >= 0 ? "R" : "L", (int)(fabsf(planTurn) + 0.5f), planDrive);
}

int auto_execute(void) // do the planned move returns 1 if a bumper hit, not used in final prject demo
{
    int deg = (int)(fabsf(planTurn) + 0.5f);
    int mm = (int)(fabsf(planDrive) * 10.0f + 0.5f);
    int moved;

    havePlan = 0; // using it up

    if (planDrive < 0.0f) { // back up
        move_backward(sensor_data, mm);
        sprintf(buf, "\r\nbacked up %.1f cm\r\n", mm / 10.0f);
        uart_sendStr(buf);
        return 0;
    }

    if (deg > 0 && planTurn >= 0) { // object on right
        turn_clockwise(sensor_data, deg);
    }
    if (deg > 0 && planTurn < 0) { // object on left
        turn_counterclockwise(sensor_data, deg);
    }

    moved = move_forward(sensor_data, mm); // stops early on a bump
    sprintf(buf, "\r\nturned %s %d deg drove %.1f of %.1f cm\r\n", planTurn >= 0 ? "right" : "left", deg, moved / 10.0f, mm / 10.0f);
    uart_sendStr(buf);

    if (sensor_data->bumpLeft || sensor_data->bumpRight) { // short object gets hit
        sprintf(buf, "\r\nhit a short object with %s backed up 5 cm press t for manual\r\n", bump_side());
        uart_sendStr(buf);
        lcd_printf("Bump %s\nt for manual", sensor_data->bumpLeft && sensor_data->bumpRight ? "both" : (sensor_data->bumpLeft ? "left" : "right"));
        move_backward(sensor_data, 50); // back off after printing since oi_update clears the bump flags
        return 1;
    }
    return 0;
}

void auto_h(void) // one h press in auto mode to do planned move, not used in final prject demo
{
    if (bumpStop) { // waiting on the user
        uart_sendStr("\r\nbumped earlier press t to switch to manual\r\n");
        return;
    }

    if (havePlan) { // second press do the move first
        if (auto_execute()) { // bumper hit
            bumpStop = 1;
            return;
        }
    }

    auto_plan(); // then scan and plan the next one
}

void toggle_mode(void) // t key to toggle auto and manual, not used in final prject demo
{
    autoMode = !autoMode;
    havePlan = 0; // old plan is stale after a mode change
    bumpStop = 0; // let auto run again
    selected = -1;

    if (autoMode) {
        uart_sendStr("\r\n== auto mode ==  h = scan and plan then h again to do it  t = manual\r\n");
        lcd_printf("AUTO mode\nh scan plan go");
    } else {
        uart_sendStr("\r\n== manual mode ==  wasd drive  m scan  1-8 turn to obj  t = auto\r\n");
        lcd_printf("MANUAL mode\nwasd  m scan");
    }
}

