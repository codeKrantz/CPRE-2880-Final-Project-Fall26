
#define MOVEMENT_H_ 


#include <FileDownloads/open_interface.h>
extern float currentAngle;
extern float currentYDist;

int move_forward(oi_t *sensor, int millimeters);

void move_backward(oi_t *sensor, int millimeters);

void turn_clockwise(oi_t *sensor, int degrees);

void turn_counterclockwise(oi_t *sensor, int degrees);

void two_beeps(void);

void three_beeps(void);

void finish_beeps(void);


