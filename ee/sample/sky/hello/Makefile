# freesce SKY hello -- build and run the hello sample on the simulator.
#
#   make          build hello.elf
#   make run      build and run on the sim (/usr/local/freesce/ee/gcc/bin/ee-run)
#   make clean
#
# Uses only the installed drop-in SDK at /usr/local/freesce:
# crt0_sky.o + libkernl_sky.a are the simulator flavours (no kernel on
# SKY), app.cmd is the EE link script.

PATH := /usr/local/freesce/ee/gcc/bin:$(PATH)

CC     = ee-gcc
F      = /usr/local/freesce/ee/lib
SIM   ?= /usr/local/freesce/ee/gcc/bin/ee-run
CFLAGS = -O2 -mno-abicalls

OBJS = hello.o monitor.o monitor_s.o

hello.elf: $(OBJS)
	$(CC) -nostartfiles -o $@ \
	  $(F)/crt0_sky.o $(F)/crti.o $(F)/crtbegin.o \
	  $(OBJS) -Wl,-T,$(F)/app.cmd -L$(F) -lkernl_sky \
	  $(F)/crtend.o $(F)/crtn.o -lgcc

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(CC) -c $< -o $@

run: hello.elf
	$(SIM) hello.elf

clean:
	rm -f *.o *.elf

.PHONY: run clean
