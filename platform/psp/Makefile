TARGET = cpusim
OBJS = main.o ../../core/sim.o
INCDIR = ../../core
CFLAGS = -O2 -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
LIBS = -lpspgu -lpspge -lpspdebug -lpspdisplay -lpspctrl -lpspkernel
BUILD_PRX = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = CPUSim 2D
PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
