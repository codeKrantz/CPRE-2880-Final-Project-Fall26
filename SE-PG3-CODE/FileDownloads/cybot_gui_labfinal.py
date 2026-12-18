

import socket
import os
import tkinter as tk
from tkinter import messagebox
import numpy as np
from matplotlib.figure import Figure
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

HOST = "192.168.1.1"
PORT = 288

# same plot settings as the plot script
max_distance_m = 1.0  # outer ring anything farther is drawn on the edge
NO_OBJECT_CM = 300  # cleaned ir this big means nothing there
currentAngle = 0.0

# log lives in the same folder as this file so the old plot script can still use it
folder = os.path.dirname(os.path.abspath(__file__))
LOG_FILE = os.path.join(folder, "lab11_part4_log.txt")

# connect to the cybot once at startup
try:
    cybot = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    cybot.settimeout(5)
    cybot.connect((HOST, PORT))
    cybot.settimeout(None)  # scans take a while so no timeout when reading
    cybot_file = cybot.makefile("rb")  # file object so we can use readline
except OSError as e:
    cybot = None
    print("could not connect to cybot:", e)

#takes each line read of the last thing sent back to the client and puts them in an array 
def read_reply():
    # a reply can be many lines so keep reading until the bot sends done
    lines = []
    log = open(LOG_FILE, "a")  # append so every scan is kept
    while True:
        line = cybot_file.readline().decode(errors="ignore")
        if line == "":  # connection closed
            break
        print(line, end="")  # bot text shows in the terminal
        log.write(line.replace("\r", ""))  # drop \r so the plot script does not see blank lines
        lines.append(line)
        if line.strip() == "done":  # bot finished this command
            break
    log.close()
    return lines

# gets the scan data sent from the bot
def get_scan(lines):
    # pull the angle ping and cleaned ir columns out of the scan table
    angles = []
    pings = []
    irs = []
    in_table = False
    for line in lines:
        cols = line.split()
        if len(cols) > 0 and cols[0] == "Degrees":  # header of the scan table
            names = [c.lower() for c in cols]
            ping_col = names.index("ping(cm)")
            ir_col = names.index("irclean(cm)")
            in_table = True
        elif in_table:
            if len(cols) != len(names):  # blank line means the table is over
                in_table = False
            else:
                angles.append(float(cols[0]))
                pings.append(float(cols[ping_col]))
                irs.append(float(cols[ir_col]))
    return angles, pings, irs

#this is the value for the current Angle and the current Y Distance traveled
def get_value(lines, label):
    # value is on the line after the label
    for i, line in enumerate(lines):
        if label in line and i + 1 < len(lines):
            return float(lines[i + 1].strip())
    return None
            
            
            
    

#plot setup from old scripts
def setup_plot(title):
    # old script code
    ax.set_rmax(max_distance_m)
    ax.set_rticks([0.25, .5, .75, 1.0])  # distance rings every 50 cm
    ax.set_rlabel_position(-22.5)  # where the ring labels go
    ax.set_thetamax(180)  # only 0 to 180 deg
    ax.set_xticks(np.arange(0, np.pi + .1, np.pi / 4))  # angle ticks every 45 deg
    ax.grid(True)
    ax.set_title(title, size=11, y=1.0, pad=-14)


def draw_plot(angles, pings, irs):
    # function draws the plot 
    ax.clear()  # wipe the old scan

    angle_radians = (np.pi / 180) * np.array(angles)  # degrees to radians

    ping = np.array(pings) / 100  # cm to m
    ping = np.minimum(ping, max_distance_m)  # bad pings sit on the edge instead of vanishing

    ir = np.array(irs)
    ir = np.where(ir >= NO_OBJECT_CM, np.nan, ir / 100)  # background becomes a gap in the line
    ir = np.minimum(ir, max_distance_m)

    ax.plot(angle_radians, ping, color='r', linewidth=3.0, label='PING')
    ax.plot(angle_radians, ir, color='b', linewidth=2.0, label='IR cleaned')

    setup_plot("last scan")
    ax.legend(loc='lower left', bbox_to_anchor=(0.0, 0.0), fontsize=10)
    canvas.draw()  # nothing changes on screen until this


def send_command(cmd, text):
    # send one command letter then wait for the bot to finish
    if cybot is None:
        messagebox.showerror("not connected", "no connection to the cybot")
        return
    status.config(text="sent: " + text + "  waiting for the bot")
    window.update()  # show the status before we wait
    try:
        cybot.sendall(cmd)
        lines = read_reply()
    except OSError as e:
        status.config(text="send failed")
        messagebox.showerror("send failed", str(e))
        return
    status.config(text="done: " + text)

    angles, pings, irs = get_scan(lines)
    if len(angles) > 0:  # only scans have a table so moves leave the plot alone
        draw_plot(angles, pings, irs)

    currentAngle = get_value(lines, "Current Angle:")
    if currentAngle is not None:
        angle_text.config(text=f"Current Angle: {currentAngle:.2f}")

    y_dist = get_value(lines, "Current Y Dist:")
    if y_dist is not None:
        y_text.config(text=f"Forward (Y): {y_dist / 10:.1f} cm")  # bot sends mm
    


def move_forward():
    send_command(b"w", "forward 10 cm")


def move_backward():
    send_command(b"s", "backward 10 cm")


def turn_left():
    send_command(b"a", "turn left 15 deg")


def turn_right():
    send_command(b"d", "turn right 15 deg")


def scan():
    send_command(b"m", "scan")

def finish():
    send_command(b"f", "finish")


def key_press(event):
    # wasd or arrow keys drive and m scans, f is for driver saying demo is finished
    key = event.keysym.lower()
    if key == "w" or key == "up":
        move_forward()
    elif key == "s" or key == "down":
        move_backward()
    elif key == "a" or key == "left":
        turn_left()
    elif key == "d" or key == "right":
        turn_right()
    elif key == "m":
        scan()
    elif key == "f":
        finish()


def on_close():
    # close the socket before the window goes away
    if cybot is not None:
        cybot.close()
    window.destroy()


# build the window
window = tk.Tk()
window.title("cybot control")

forward_button = tk.Button(window, text="forward (w)", width=14, height=2, command=move_forward)
forward_button.grid(row=0, column=1, padx=5, pady=5)

left_button = tk.Button(window, text="left (a)", width=14, height=2, command=turn_left)
left_button.grid(row=1, column=0, padx=5, pady=5)

scan_button = tk.Button(window, text="scan (m)", width=14, height=2, command=scan)
scan_button.grid(row=1, column=1, padx=5, pady=5)

right_button = tk.Button(window, text="right (d)", width=14, height=2, command=turn_right)
right_button.grid(row=1, column=2, padx=5, pady=5)

backward_button = tk.Button(window, text="backward (s)", width=14, height=2, command=move_backward)
backward_button.grid(row=2, column=1, padx=5, pady=5)

finish_button = tk.Button(window, text="finish (f)", width=14,height=2, command=finish)
finish_button.grid(row=0, column=0, padx=5, pady=5)

#connection status
status = tk.Label(window, text="connected" if cybot else "not connected")
status.grid(row=3, column=0, columnspan=3, pady=10)

#current angle facing status
angle_message = f"Current Angle: {currentAngle}"
angle_text = tk.Label(window, text=angle_message)
angle_text.grid(row=4, column=0, columnspan=3, pady=10)

#forward distance traveled status
y_text = tk.Label(window, text="Forward (Y): 0.0 cm")
y_text.grid(row=5, column=0, columnspan=3, pady=10)

# plot area to the right of the buttons
fig = Figure(figsize=(6, 4))  # a figure that lives in our window instead of its own, 6 inches wide 4 tall
ax = fig.add_subplot(projection='polar')  # makes the plot view polar
setup_plot("no scan yet")
canvas = FigureCanvasTkAgg(fig, master=window)  # turns the figure into a tkinter widget
canvas.get_tk_widget().grid(row=0, column=3, rowspan=4, padx=10, pady=10) # get_tk_widget gives the tkinter widget which is placed onto the gui with .grid
canvas.draw() # physically makes the drawing of the plot on screen

window.bind("<Key>", key_press)  # keypresses drive too
window.protocol("WM_DELETE_WINDOW", on_close)

# hand control to tkinter so it waits for clicks and keys
window.mainloop()
