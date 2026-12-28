#!/usr/bin/env python3
# imclicker.py
# actually this is more or less a copy of cc1.py
# but cc1.py is a terrible name! So imclicker.py
# (image clicker) is alot better.
# alt+ mouse left lick to pan
# normal mouse left lick to record focus point.
# ESC to leave this script, note that q will not do. In this sense it behaves like alsamixer


import sys, cv2, numpy as np
from pathlib import Path

argquan=len(sys.argv)
if argquan != 2:
    print("This script requires one argument: a JPEG image filename")
    print("your mouse clicks over the image will be recorded in a file with extension \"conft\".")
    print("Press ESC to leave this program")
    sys.exit(2)
else:
    print("AOK. Press ESC (not Alt-F4) to leave this program")

# somewhat incredibly for me, img is a string and now becomes a variable:
img = cv2.imread(sys.argv[1])
# we now use the .shape() method to get widht and height of input image
# print(f"Input jpg width={img.shape[0]} height={img.shape[1]}\n")
# imgrot = cv2.rotate(img, cv2.ROTATE_90_CLOCKWISE)
if img.shape[0] > img.shape[1]:
    img = cv2.rotate(img, cv2.ROTATE_90_COUNTERCLOCKWISE)

# Mouse callback function
global click_list
positions, click_list = [], []

def callback(event, x, y, flags, param):
    if event == 1: click_list.append((x,y))

cv2.namedWindow('img', cv2.WINDOW_NORMAL) # WINDOW_AUTO is the default, but NROMAL is best for my purposes.
cv2.setMouseCallback('img', callback)

# Mainloop - show the image and collect the data
while True:
    cv2.imshow('img', img)    
    # Wait, and allow the user to quit with the 'esc' key
    k = cv2.waitKey(1)
    # If user presses 'esc' break 
    if k == 27: break        
cv2.destroyAllWindows()

# no clicks? Then leave any existing conft file alone, instead of emptying it.
if not click_list:
    print("No clicks recorded, conft file not written.")
    sys.exit(0)

# set output text file
fout = Path(sys.argv[1]).with_suffix(".conft") # next to the image, where the other programs look for it
with open(fout, 'w') as outfile:
    for position in click_list:
        # print(f"%s", position[0])
        # print(f"%s", position[1])
        outfile.write(f"{position[0]}\n")
        outfile.write(f"{position[1]}\n")
