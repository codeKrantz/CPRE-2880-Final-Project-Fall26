# CyDog — Robotic Navigation Assistant

**Iowa State University · CprE 2880: Embedded Systems I · Fall 2026**  
**Team SE-PG3**

CyDog is an embedded robotics prototype designed to explore how a robotic navigation assistant could supplement existing mobility aids for people with visual impairments. Built on Iowa State's CyBot platform, CyDog combines ultrasonic and infrared ranging, a servo-driven sensor sweep, wheel odometry, bumper and cliff detection, wireless communication, and audible feedback.

The final project integrates register-level C firmware on a Texas Instruments TM4C123GH6PM microcontroller with a Python desktop control interface. An operator uses live sensor visualizations to navigate a simulated sidewalk, while the robot automatically checks for hazards during forward movement.

> **Project scope:** CyDog is a supervised educational prototype, not a certified mobility device. The final demonstration used operator-controlled movement and destination confirmation, rather than fully autonomous navigation. It is intended for a controlled laboratory test field, not real streets, traffic, or unsupervised use by a person relying on it for safety.

## Table of contents

- [Project motivation](#project-motivation)
- [User-centered design](#user-centered-design)
- [Features and implementation status](#features-and-implementation-status)
- [System architecture](#system-architecture)
- [Hardware and embedded peripherals](#hardware-and-embedded-peripherals)
- [Sensor scanning and object detection](#sensor-scanning-and-object-detection)
- [Movement and hazard response](#movement-and-hazard-response)
- [Python graphical user interface](#python-graphical-user-interface)
- [Communication protocol](#communication-protocol)
- [Repository structure](#repository-structure)
- [Setup and operation](#setup-and-operation)
- [Test field and demonstration](#test-field-and-demonstration)
- [Earlier laboratory navigation modes](#earlier-laboratory-navigation-modes)
- [Limitations and future improvements](#limitations-and-future-improvements)
- [Team and acknowledgments](#team-and-acknowledgments)
- [Research references](#research-references)

## Project motivation

Navigating unfamiliar public environments can be challenging for people with visual impairments, especially when obstacles, uneven surfaces, pedestrians, and changes in a route are difficult to identify. White canes and guide dogs provide essential mobility support, but the team investigated whether additional sensor-based information could complement these established tools.

Our project proposal identified several representative challenges:

- Large obstacles such as posts, benches, and traffic cones.
- Small objects or debris below the height of forward-facing ranging sensors.
- Potholes and changes in the walking surface.
- Staying within the boundaries of a designated route.
- Recognizing arrival at a destination.
- Providing clear, understandable feedback about the robot's surroundings and status.

CyDog translates these problems into a laboratory-scale embedded system. Rather than relying on a memorized course, an operator can inspect fresh range data and command incremental movements through an unfamiliar test field.

## User-centered design

The team conducted secondary research on two user groups and used empathy maps, point-of-view statements, and prototype sketches to develop the project requirements.

| User group | Identified needs | Design response |
| --- | --- | --- |
| People with visual impairments | Additional obstacle awareness, independence, confidence, and understandable feedback | Ranging sensors, contact detection, cliff sensing, and audible status signals |
| Bystanders and pedestrians | Awareness of shared space, fewer unexpected collisions, and respectful communication | Obstacle visualization and controlled movement around nearby objects |

The overall objective was to investigate how sensing and communication could support safer interactions in shared environments without replacing established mobility techniques. The proposal's empathy maps represented research-informed perspectives, not direct interviews or clinical validation.

The design process included a user-centered sketch of a sidewalk scenario, a technical-centered sketch of the CyBot components, a Lotus Blossom brainstorming diagram, and a test-field layout connecting laboratory objects to real-world obstacles.

## Features and implementation status

The proposal established seven functional requirements. The table below distinguishes the design goals from the final source implementation.

| Requirement | Final implementation |
| --- | --- |
| Communication | TCP socket communication from a Python GUI through the CyBot Wi-Fi/UART connection; UART text responses and LCD status messages |
| Movement | Forward and reverse steps of 10 cm and in-place turns of 15° using the Open Interface |
| Object detection | 180° servo sweep with ultrasonic PING and infrared readings; filtered scan data and object-width estimates |
| Object avoidance | Operator chooses routes using the live polar scan; forward motion stops on contact, cliff detection, or a boundary signal |
| Boundary adherence | Forward movement checks cliff reflectance signals against a threshold of 2600 and issues an audible alert when exceeded |
| Arrival at destination | Operator confirms arrival using the finish command; firmware displays `FINISH REACHED` and plays an ascending tone sequence |
| User interface | Tkinter control buttons and keyboard shortcuts, Matplotlib polar visualization, heading and forward displacement, terminal output, LCD, and speaker alerts |

Additional capabilities retained from earlier course labs include object selection, approach-distance calculations, and a stepwise automatic approach to the smallest detected object. Those modes were **not used in the final project demonstration**.

## System architecture

CyDog is divided into three cooperating layers: the desktop application, the embedded controller, and the mobile robot hardware.

```mermaid
flowchart TD
    U["Operator"] --> GUI["Python GUI — Tkinter + Matplotlib"]
    GUI <-->|"TCP socket / text replies"| WIFI["CyBot Wi-Fi bridge"]
    WIFI <-->|"UART1 · 115200 baud"| MCU["TM4C123GH6PM"]
    MCU --> SERVO["Timer1B PWM — servo"]
    IR["IR range sensor"] --> ADC["ADC0 SS3"]
    ADC --> MCU
    MCU <-->|"Trigger / echo"| PING["PING ultrasonic sensor"]
    MCU <-->|"Open Interface"| BASE["Mobile robot base"]
    BASE --> W["Drive wheels"]
    BASE --> S["Bumper, cliff and odometry sensors"]
    BASE --> A["Internal speaker"]
    MCU --> LCD["LCD status display"]
```

### Command execution

1. The operator clicks a GUI button or presses a supported key.
2. The desktop client sends a single-byte command over the TCP connection.
3. The Wi-Fi bridge transfers the command to the microcontroller's UART.
4. [`main_Final.c`](SE-PG3-CODE/FileDownloads/main_Final.c) dispatches the command to scanning, movement, or finish logic.
5. Firmware interacts with the embedded peripherals or mobile base and sends text results.
6. The microcontroller reports heading and forward displacement and terminates the response with `done`.
7. Python parses the response, updates the GUI, and appends the returned text to a local log.

## Hardware and embedded peripherals

| Component | Role | Peripheral / implementation |
| --- | --- | --- |
| TI TM4C123GH6PM (ARM Cortex-M4) | Central embedded controller | Register-level C firmware, 16 MHz timing assumptions |
| IR distance sensor | Analog ranging and object-edge detection | PB4 / AIN10, ADC0 sample sequencer 3 |
| PING ultrasonic sensor | Echo time-of-flight ranging | PB3 / T3CCP1, Timer3B input capture |
| Servo motor | Rotates both range sensors through 0–180° | PB5 / T1CCP1, Timer1B PWM |
| Wi-Fi-to-UART bridge | Wireless host communication | PB0/PB1, UART1, 115200 baud |
| CyBot mobile base | Wheel control, odometry, bump/cliff sensors, sound | Open Interface library; UART4 |
| LCD | Local feedback and debugging | Course LCD library using GPIO ports D and F |
| Timer utility | Delays, timing and timeouts | Course Timer library, including Timer5 |

The robot implements its own ADC, PING, servo, and UART drivers rather than using the earlier high-level CyBot scanning library. The course-provided LCD, timer, and Open Interface code supplies supporting services.

### Infrared sensor — ADC

[`adc.c`](SE-PG3-CODE/FileDownloads/adc.c) initializes PB4 in analog mode, configures ADC0 sample sequencer 3 for channel AIN10, and selects software triggering. Each call to `adc_read()`:

1. Starts a conversion using `ADC0_PSSI_R`.
2. Polls `ADC0_RIS_R` until the conversion completes.
3. Reads the 12-bit result from `ADC0_SSFIFO3_R` (0–4095).
4. Clears the completion flag with `ADC0_ISC_R`.

The scan routine averages 16 ADC readings per angle, spaced 1 ms apart, to reduce noise. An empirical power-law fit obtained during calibration converts the averaged reading into centimeters:

```text
IR distance (cm) = 2475494.63 × raw_ADC^(-1.57171)
```

The active coefficients in [`simplemission.h`](SE-PG3-CODE/FileDownloads/simplemission.h) are labeled as calibration values from bot 24. A zero or negative raw reading is treated as background. The relationship is sensor-specific and may require recalibration on another robot.

### Ultrasonic sensor — Timer input capture

[`ping.c`](SE-PG3-CODE/FileDownloads/ping.c) sends a trigger on PB3, then changes the pin to timer capture input. Timer3B operates in edge-time capture mode using a 24-bit down-counter. An interrupt handler records the rising and falling edges of the echo pulse; the difference gives the round-trip time in clock ticks.

A 50 ms echo timeout returns `-1`. The ranging layer converts this to a 350 cm background reading. The firmware also accounts for a counter wrap and spaces successive PING measurements by 20 ms.

The time-of-flight conversion is:

```text
distance = speed_of_sound × round_trip_time / 2

distance (cm) ≈ echo_ticks × 0.0010719
```

The conversion assumes a 16 MHz timer clock and a speed of sound of approximately 343 m/s. The division by two accounts for sound traveling to the obstacle and back.

### Servo — PWM

[`servo.c`](SE-PG3-CODE/FileDownloads/servo.c) uses Timer1B PWM to control sensor orientation. The firmware interpolates between calibrated timer-match values and limits commanded positions to 0–180° in normal operation.

| Calibration parameter | Active value |
| --- | ---: |
| PWM period | 240,000 ticks (15 ms at 16 MHz) |
| 0° match | 232,694 |
| 180° match | 204,012 |
| Calibration mode | Disabled (`SERVO_CAL_MODE = 0`) |

The servo match values in [`servo.h`](SE-PG3-CODE/FileDownloads/servo.h) are labeled for bot 9. The driver estimates settling time from the requested angular movement, adds a fixed wait, and returns when the servo should be in position. There is no independent servo position feedback in this implementation.

## Sensor scanning and object detection

The scan and analysis pipeline is implemented in [`simplemission.c`](SE-PG3-CODE/FileDownloads/simplemission.c).

### 1. Collect a scan

When the operator requests a scan (`m`), the robot rotates the servo to 0° and sweeps to 180° in 2° increments, collecting **91 measurement pairs**. At each position it waits for the sensors to settle, averages the ADC measurements, and records an ultrasonic measurement.

The firmware stores the data in four arrays:

| Array | Contents |
| --- | --- |
| `ir_raw_array` | Averaged ADC count |
| `ir_cm_array` | Calibrated IR distance |
| `ir_clean_array` | Filtered infrared distance for object detection |
| `ping_sweep_array` | PING distance at each sweep angle for visualization |

### 2. Filter IR readings

Infrared readings are processed to reduce false detections.

- Classify distances of 80 cm or greater as background, represented by 350 cm.
- Exclude two readings at each edge of the scan.
- Fill isolated one-reading gaps when adjacent object distances differ by no more than 14 cm.
- Remove runs shorter than two readings.
- Apply a three-sample median to readings inside an object.

### 3. Identify objects

The firmware identifies contiguous groups of cleaned IR readings. A transition to background or a distance jump greater than 14 cm ends an object. Objects must span at least 4° and the object array can store up to eight detections.

Each `object_t` stores the start, end, and center angles, angular width, average IR distance, PING distance, chosen distance, estimated physical width, and reliability flags.

### 4. Validate using PING

The servo repositions to each object's center angle and takes three ultrasonic readings. Their median is compared with the estimated IR distance. Objects with a discrepancy greater than 14 cm are treated as potential false positives (ghosts) and discarded. When the sensors agree, the ultrasonic distance is used for the width estimate.

### 5. Calculate object width

The difference between the start and end angle gives radial width. With a central distance measurement, the object's apparent linear width is approximated as a chord:

```text
radial_width = end_angle − start_angle
theta = radial_width × π / 180
linear_width = 2 × distance × sin(theta / 2)
```

This is a geometric estimate, not a guaranteed physical measurement. Objects beyond 60 cm or near the scan's edges are excluded from smallest-object selection because their widths may be unreliable.

### 6. Report results

The firmware prints a complete scan table and detected-object table, identifies the smallest reliable radial and linear widths, and points the servo toward the smallest reliable linear-width object when one is available. This provides information for the operator; it does not automatically steer the robot around that object during the final demonstration.

## Movement and hazard response

[`movement.c`](SE-PG3-CODE/FileDownloads/movement.c) implements wheel movements through the mobile base's Open Interface. Movement routines call `oi_update()` to obtain incremental distance, angle, and sensor information.

| Movement | Nominal amount | Wheel speed |
| --- | ---: | ---: |
| Forward | 100 mm | 150 mm/s |
| Reverse | 100 mm | 150 mm/s in reverse |
| Left turn | 15° | 75 mm/s, opposite wheel directions |
| Right turn | 15° | 75 mm/s, opposite wheel directions |

For forward movement, the robot monitors hazards on each sensor update and stops its wheels after completing the requested distance or detecting a hazard.

### Hazard handling

| Event | Detection | Firmware response |
| --- | --- | --- |
| Large obstacle | IR and PING scan | Visualize its location; operator selects a route around it |
| Small obstacle / debris | Left or right bumper contact | Stop forward movement and report the bumper hit through UART |
| Simulated hole / drop-off | Front or side cliff flags | Stop forward movement, report the hazard location, and play three high tone notes |
| Simulated sidewalk boundary | Any of four cliff reflectance signals above 2600 | Stop forward movement, report the boundary location, and play two beeps |
| Destination | Operator presses `f` | Send arrival status, update LCD, and play an ascending ten-note sequence |

The normal manual mode does **not** automatically reverse after a bumper or cliff event. The operator decides how to recover. The hazard checks are in `move_forward()`; the reverse and turning functions do not implement equivalent checks. Audible alerts are implemented for holes, boundaries, and arrival, but the current bumper branch reports contact by text rather than playing a dedicated beep.

### Heading and forward displacement

The firmware initializes heading to 90° and cumulative forward displacement to 0 mm. It updates the heading using the base's incremental turn angle and calculates the component of each wheel-odometry distance along the original forward axis:

```text
currentYDist += sensor_distance_mm × sin(currentAngle × π / 180)
```

The GUI shows this signed Y displacement in centimeters. It is not a full x/y map, GPS location, or total path length, and can drift as wheel odometry accumulates errors.

## Python graphical user interface

The desktop application, [`cybot_gui_labfinal.py`](SE-PG3-CODE/FileDownloads/cybot_gui_labfinal.py), combines Tkinter, NumPy, Matplotlib, and Python sockets.

It provides:

- Clickable forward, backward, left, right, scan, and finish controls.
- Equivalent keyboard commands for driving and scanning.
- A live polar visualization of the most recent sensor sweep.
- Red ultrasonic PING data and blue cleaned IR data.
- A semicircular 0–180° plot with distance rings at 0.25, 0.50, 0.75, and 1.00 meters.
- A connection and command-status label.
- Current heading and forward displacement displays.
- Terminal output and a persistent text log for debugging and post-demonstration analysis.

PING readings beyond the plot radius are clamped to the outer ring, while cleaned infrared background readings of at least 300 cm appear as gaps rather than artificial obstacles. The last scan stays visible when the operator moves or turns, so a new scan is needed to refresh it from the robot's new location.

### Controls used in the demonstration

| Key | GUI action |
| --- | --- |
| `W` / Up arrow | Move forward 10 cm |
| `S` / Down arrow | Move backward 10 cm |
| `A` / Left arrow | Turn left 15° |
| `D` / Right arrow | Turn right 15° |
| `M` | Perform a full sensor scan |
| `F` | Mark destination reached and play arrival tones |

Each command waits for the firmware's reply before processing the results. Scan requests may take several seconds.

## Communication protocol

The GUI opens a TCP socket to the CyBot Wi-Fi bridge using the configured defaults:

| Setting | Value |
| --- | --- |
| Robot IP address | `192.168.1.1` |
| TCP port | `288` |
| Firmware UART | UART1 |
| Baud | 115200 |
| UART framing | 8 data bits, no parity, one stop bit |

Commands are single ASCII bytes (for example, `b"m"`), not newline-delimited strings. Firmware replies contain CRLF-separated text and may include scan tables, object tables, motion status, and hazard notifications.

The Python client reads until a line containing exactly `done` after whitespace removal. This terminator marks the completion of each command, allowing variable-length scan data and ordinary response messages to share the same connection.

Example response structure (illustrative numbers; not recorded test results):

```text
Degrees  IRraw  IR(cm)  IRclean(cm)  Ping(cm)
0        1000   47.6    350.0       52.1
2        1010   46.9    350.0       51.8
...

Current Angle:
90.000000
Current Y Dist:
100.000000
done
```

The GUI searches the scan table for the `Ping(cm)` and `IRclean(cm)` headers instead of hardcoding their column indexes. It also finds numeric telemetry on the line after each corresponding label. All received lines are appended to `lab11_part4_log.txt` in the script's directory; this log is created at runtime.

## Repository structure

```text
CPRE-2880-Final-Project-Fall26/
├── README.md
└── SE-PG3-CODE/
    └── FileDownloads/
        ├── main_Final.c
        ├── simplemission.c
        ├── simplemission.h
        ├── movement.c
        ├── movement.h
        ├── adc.c
        ├── adc.h
        ├── ping.c
        ├── ping.h
        ├── servo.c
        ├── servo.h
        ├── uart_extra_help.c
        ├── uart_extra_help.h
        ├── open_interface.c
        ├── open_interface.h
        ├── Timer.c
        ├── Timer.h
        ├── lcd.c
        ├── lcd.h
        ├── tm4c123gh6pm_startup_ccs.c
        └── cybot_gui_labfinal.py
```

| Source file | Responsibility |
| --- | --- |
| [`main_Final.c`](SE-PG3-CODE/FileDownloads/main_Final.c) | Firmware entry point, initialization, command dispatch and response framing |
| [`simplemission.c/h`](SE-PG3-CODE/FileDownloads/simplemission.c) | Scan acquisition, IR calibration and cleanup, object detection, geometric calculations, manual control and retained lab navigation logic |
| [`movement.c/h`](SE-PG3-CODE/FileDownloads/movement.c) | Wheel movement, heading/displacement tracking, hazard checks and sound patterns |
| [`adc.c/h`](SE-PG3-CODE/FileDownloads/adc.c) | Register-level infrared ADC driver |
| [`ping.c/h`](SE-PG3-CODE/FileDownloads/ping.c) | Ultrasonic trigger, input capture, interrupt handler, and echo timing |
| [`servo.c/h`](SE-PG3-CODE/FileDownloads/servo.c) | PWM generation, servo positioning and calibration |
| [`uart_extra_help.c/h`](SE-PG3-CODE/FileDownloads/uart_extra_help.c) | UART1 setup and character/string communication; also contains optional receive-interrupt support |
| [`open_interface.c/h`](SE-PG3-CODE/FileDownloads/open_interface.c) | Course base interface: wheel commands, sensor packets and music |
| [`Timer.c/h`](SE-PG3-CODE/FileDownloads/Timer.c) | Course timing services |
| [`lcd.c/h`](SE-PG3-CODE/FileDownloads/lcd.c) | Course LCD driver and formatted status output |
| [`tm4c123gh6pm_startup_ccs.c`](SE-PG3-CODE/FileDownloads/tm4c123gh6pm_startup_ccs.c) | TM4C123 startup code and interrupt vector table |
| [`cybot_gui_labfinal.py`](SE-PG3-CODE/FileDownloads/cybot_gui_labfinal.py) | Client, GUI, visualization, telemetry parsing and logging |

Hardware configuration constants are concentrated in `servo.h`, `simplemission.h`, `movement.c`, and the Python script.

## Setup and operation

### Prerequisites

- A compatible course CyBot platform equipped with the TM4C123GH6PM controller, mobile base, servo, IR and PING sensors, bump/cliff sensors, LCD, speaker, and Wi-Fi bridge.
- Texas Instruments Code Composer Studio (CCS) or a compatible course-configured toolchain.
- TivaWare device headers and DriverLib interrupt support.
- Python 3 with Tkinter and a desktop graphical environment.
- NumPy and Matplotlib.

### 1. Clone the repository

```bash
git clone https://github.com/codeKrantz/CPRE-2880-Final-Project-Fall26.git
cd CPRE-2880-Final-Project-Fall26
```

### 2. Build and deploy the embedded firmware

This repository contains source files, not a complete standalone CCS project with a linker command file or build configuration. Use the course's working CyBot CCS project as the starting point.

1. Configure the target as TM4C123GH6PM and follow the course's established flashing/debugging procedure.
2. Add the C source and header files from `SE-PG3-CODE/FileDownloads/` to the CCS project.
3. Set include paths for the project root containing `FileDownloads/`, TivaWare headers and DriverLib.
4. Use `main_Final.c` as the application entry point and include only one startup/vector-table implementation.
5. Ensure the course-supported C math and formatted I/O functions are available.
6. Check filename capitalization when building on a case-sensitive system (notably the `timer.h` reference in the UART source versus `Timer.h`).
7. Verify sensor connections and calibrate the IR fit and servo endpoints for the specific robot.
8. Build, flash and run the firmware. The LCD should transition to the manual-mode display.

### 3. Install the Python dependencies

```bash
python -m pip install numpy matplotlib
```

On Linux, Tkinter may require a separate operating-system package such as `python3-tk`. The socket, OS and Tkinter modules are otherwise used directly from Python's standard library.

### 4. Connect the host to CyBot

Connect the computer to the robot's configured Wi-Fi network and confirm its TCP endpoint. If the assigned robot has a different network configuration, edit `HOST` and `PORT` near the top of the Python script.

### 5. Launch the control interface

```bash
cd SE-PG3-CODE/FileDownloads
python cybot_gui_labfinal.py
```

The client attempts to connect immediately. If the connection fails, verify the network, robot power, firmware, address and port, then restart the GUI.

### 6. Operate in a controlled test field

1. Place the robot inside the designated start area under supervision.
2. Scan the surrounding area with `M`.
3. Inspect the polar plot and select a clear direction.
4. Turn or advance incrementally using the movement controls, rescanning as necessary.
5. If a hazard is detected, stop and verify the surroundings before commanding recovery.
6. At the designated destination, press `F` to play the arrival sequence.
7. Close the GUI when finished.

## Test field and demonstration

The proposed test field represented a sidewalk or crossing scenario using laboratory objects. Its purpose was to evaluate the integration of sensor detection, motion, boundary awareness, and user communication in a controlled environment.

| Test-field element | Real-world analogy | Intended demonstration |
| --- | --- | --- |
| Tall or wide objects | Bench, lamp post, cone | Detect an obstacle in the IR/PING sweep and steer around it |
| Narrow pillars | Pedestrians or poles | Detect smaller angular-width obstacles and plan a clear path |
| Short object | Rock or debris | Bumper stops forward movement and reports contact when the range sensors miss it |
| Simulated hole | Pothole or drop-off | Cliff sensor stops forward motion and triggers hazard tones |
| Double white tape | Edge of designated path | Reflectance threshold stops forward movement and triggers boundary beeps |
| Four-pillar destination zone | End of a crossing or route | Operator maneuvers into the zone and confirms arrival |

These elements and the scenario come from the project proposal. The final source documents the implemented behavior and identifies manual control as the demonstration mode; this repository does not include recorded trial results, a measured success rate, or a validated obstacle-avoidance benchmark.

### Suggested verification checklist

- [ ] Verify that the servo can sweep the calibrated range without obstruction.
- [ ] Check IR readings at several known distances and compare them with PING.
- [ ] Confirm that each scan produces 91 rows and refreshes the GUI.
- [ ] Compare the estimated width of a known object against its measured width.
- [ ] Verify 100 mm movements and 15° turns on a flat surface.
- [ ] Test left and right bumper contact with a safe laboratory obstacle.
- [ ] Test simulated cliff and tape-boundary detection under supervision.
- [ ] Verify heading/displacement updates and GUI log contents.
- [ ] Confirm the destination message and arrival tones.

## Earlier laboratory navigation modes

Some code in the repository predates the final CyDog demonstration.

- `1`–`8` can select a detected object in firmware and turn the base toward it.
- With an object selected, `w` requests a partial approach based on the estimated geometry; the selection is cleared after moving.
- `t` toggles between manual mode and the retained automatic approach mode.
- `h` in automatic mode scans and plans a movement; a subsequent `h` executes the plan and scans again. The target is the smallest reliable object, with a goal distance of 8–13 cm.
- A separate `auto_run()` routine implements an earlier repeated approach sequence with a maximum of 15 steps; it is not invoked by the final command dispatcher.

These commands are handled in firmware but are not exposed by the final Python GUI's buttons or keyboard bindings. They are preserved for educational context, not presented as autonomous sidewalk navigation or automatic four-pillar destination recognition.

## Limitations and future improvements

CyDog demonstrates integration across sensors, firmware, networking, motion control, and data visualization, but there are important constraints.

| Current limitation | Potential improvement |
| --- | --- |
| Driver chooses the route and confirms arrival | Implement closed-loop path planning and destination recognition |
| Forward-only hazard checks | Extend hazard monitoring to turning and reverse motion; add a dedicated emergency stop |
| Bumper detection occurs after physical contact | Add lower-mounted noncontact sensing to detect debris before impact |
| Scans are requested manually and become stale after movement | Add incremental or continuous sensing and stale-data indication |
| Limited scan angle and range; IR measurements depend on calibration and reflectivity | Improve calibration, sensor fusion and coverage; evaluate error across different materials |
| GUI waits synchronously for replies; socket reads have no timeout after connecting | Use asynchronous I/O, timeouts, reconnect handling, and robust protocol validation |
| Only heading and signed Y displacement are tracked | Add X displacement, position estimation, and drift correction |
| Fixed tape threshold may vary with surface or lighting | Calibrate reflectance thresholds and test across laboratory surfaces |
| Arrival does not automatically identify the four-pillar zone | Implement robust geometric marker recognition |
| Educational prototype without documented real-world accessibility trials | Conduct supervised usability research and formal safety evaluation before considering assistive use |

The supplied source uses the base's Open Interface full-control mode. Any future autonomous operation would require more comprehensive fail-safe behavior, independent safety validation, and a design that respects users' existing mobility aids and autonomy.

## Team and acknowledgments

**Group SE-PG3 — Iowa State University, Fall 2026**

| Team member | Contributions documented in the project proposal |
| --- | --- |
| Conrad Krantz | Problem statement, application narrative, user research and empathy mapping, embedded programming, proposal revision, team communication and timeline |
| Nathan Bartle | User research and point-of-view development, user-centered and technical-centered prototype sketches, proposal revision and organization, test-field illustration and formatting |
| Anay Shah | Bystander research synthesis, empathy mapping, and point-of-view statements; contributed to the proposal |
| Connor Weiss | Bystander research and empathy mapping, test-field sketch, embedded programming and code documentation |

The project builds on Iowa State's CprE 2880 laboratory exercises and course-provided CyBot infrastructure, including the Open Interface, timer, LCD, and startup code. Original source-file attribution remains in the relevant files. No license file is currently included in the repository.

## Research references

The team's proposal used the following sources to motivate its user-centered design. These links are reproduced from the proposal bibliography (accessed November 18, 2026).

1. Blind on the Move — [Limitations of Long White Canes for the Blind and Visually Impaired](https://www.youtube.com/watch?v=KlMkJzlvWLE).
2. Centers for Disease Control and Prevention — [VEHSS Modeled Estimates: Vision Loss and Blindness](https://www.cdc.gov/vision-health-data/prevalence-estimates/vision-loss-prevalence.html).
3. Z. Rasouli Kahaki, M. Karimi, M. Taherian, and R. Simi — [Development and Validation of a White Cane Use Perceived Advantages and Disadvantages (WCPAD) Questionnaire](https://doi.org/10.1186/s40359-023-01282-4), BMC Psychology, 2023.
4. Amir Rahimi — [My White Cane Journey](https://www.afb.org/blog/entry/amir-rahimi-white-cane-day), American Foundation for the Blind.
5. Matt Shipman — [Study Uncovers How Blind and Visually Impaired Individuals Navigate Social Challenges](https://news.ncsu.edu/2022/08/blind-visually-impaired-challenges/), NC State News.
6. Wisconsin Department of Health Services — [Do's and Don'ts When Interacting With a Person Who Is Blind](https://www.dhs.wisconsin.gov/obvi/adjustment/dos-donts.htm).
7. D. Barden — [Smartphone Obsessed Aussies Are Knocking Over Blind People in the Streets](https://www.huffpost.com/archive/au/entry/smartphone-obsessed-aussies-are-knocking-over-blind-people-in-the-streets_a_23240604), HuffPost.

---

CyDog was developed as the final project for **CprE 2880 — Embedded Systems I** at Iowa State University. It brings together embedded hardware programming, sensor processing, wireless communication, robotics, desktop software, and human-centered engineering in a single integrated prototype.
