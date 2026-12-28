#!/usr/bin/env python3
# this script does what?
import sys 
import cv2 as cv

if __name__ == "__main__":
    argquan=len(sys.argv)
    if argquan != 2:
        print("This script requires one argumenti: jpg image file")
        sys.exit(2)
    
img = cv.imread(sys.argv[1]);
 
if img is None:
    sys.exit("Could not read the image.")
 
cv.imshow("Display window", img)
k = cv.waitKey(0)
