#!/usr/bin/env python3
# this script does what?
import sys 
import numpy as np
from matplotlib import pyplot as plt
import matplotlib.image as mpimg

if __name__ == "__main__":
    argquan=len(sys.argv)
    if argquan != 2:
       print("This script requires one argument")
       sys.exit(2)
    
# plt.imshow(sys.argv[1]) # no way with a jpg! I suppose it's only for plotting
img = mpimg.imread(sys.argv[1])
imgplot = plt.imshow(img)
plt.show()
