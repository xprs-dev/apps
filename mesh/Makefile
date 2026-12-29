MODULE_NAME := app
# util.c is the Alerts wapp's: strings and JSON with no libc. One copy.
MODULE_SRCS := main.c browse.c cli.c ../sdk/wapp_stations.c ../alerts/util.c
MODULE_DEPS := $(wildcard *.h) $(wildcard ../sdk/*.h) $(wildcard ../hal/*.h) ../alerts/util.h

include ../sdk/Makefile.common

# One page of the archive a tick: a tick is one piece of work (stall gate, 2026-12-29).
CFLAGS += -I../alerts -I../sdk -DW_STEP_PAGES=1
