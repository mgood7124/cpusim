TARGET = cpusim
OBJS = main.o gu_text_atlas.o ../../core/sim.o ../../libraries/input/src/cpusim_input.o ../../libraries/vector/src/cpusim_vector.o ../../libraries/font/src/cpusim_font.o ../../libraries/font/third_party/utf8proc/utf8proc.o
INCDIR = ../../core ../../libraries/input/include ../../libraries/vector/include ../../libraries/font/include ../../libraries/font/third_party/utf8proc
CFLAGS = -O2 -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
# The shared vector and font libraries are C++ translation units. Keep the
# C++ runtime after the objects so its allocation and STL symbols are resolved.
LIBS = -lstdc++ -lpspgu -lpspdebug -lpspdisplay -lpspctrl -lpspkernel
BUILD_PRX = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = CPUSim 2D
PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
