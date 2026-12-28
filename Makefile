# taking bits out of pacariodems to get the building blocks of the code.
EXECUTABLES=imdac3 imdm3 imdmsq3 inset0

CC=gcc
CFLAGS=-g -Wall
DBGCFLAGS=-g -Wall -DDBG

# pkg-config finds the right paths on any distro (Debian, Arch, ...)
PANGINCS=$(shell pkg-config --cflags pangocairo libexif)
PANGLIBS=$(shell pkg-config --libs pangocairo) -lm
PANGLIBS2=${PANGLIBS} -lcairo_jpg -ljpeg

# plain "make" builds everything that works. imdmsq3 is unfinished, so not included.
all: imdac3 imdm3 inset0

# IMage Detailer Auto Center 3
# Th isis entirely automatic. No prior information is required.
imdac3: imdac3.c
	${CC} ${CFLAGS} ${PANGINCS} -o $@ $^ ${PANGLIBS2} -lexif
# the manual version .. cc1.py has to be run first.
imdm3: imdm3.c
	${CC} ${CFLAGS} ${PANGINCS} -o $@ $^ ${PANGLIBS2} -lexif
imdmsq3: imdmsq3.c
	${CC} ${CFLAGS} ${PANGINCS} -o $@ $^ ${PANGLIBS2} -lexif

# sometimes you don't need text, and yyou can sacrifice image real estate which is not interesting.
# So take two x and y points, the first being the center of the detail and the second where to put the focused detail. 
# the centres to make them easier to to pick out.
inset0: inset0.c
	${CC} ${CFLAGS} ${PANGINCS} -o $@ $^ ${PANGLIBS2} -lexif

.PHONY: all clean

clean:
	rm -f ${EXECUTABLES}
