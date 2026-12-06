
CFLAGS		=-Wall -O3

# SDL3 is optional: -g backend only when libsdl3-dev is installed
SDL_CFLAGS	:=$(shell pkg-config --cflags sdl3 2>/dev/null)
SDL_LIBS	:=$(shell pkg-config --libs sdl3 2>/dev/null)
ifneq ($(SDL_LIBS),)
CFLAGS		+=-DUSE_SDL3 $(SDL_CFLAGS)
endif

LM		=../tools/optmath/
INC		=-I$(LM)
OBJS		=proj.o projcalc.o projgrph.o projfile.o
LIBS		=$(LM)matrices.o $(LM)vectors.o -L/usr/X11R6/lib -lX11 -lm $(SDL_LIBS)

all:		
		make dep
		make proj

proj:           $(OBJS)
		g++   $(CFLAGS) $(INC) -o proj $(OBJS) $(LIBS)

$(OBJS):	projtype.h $(LM)matrices.h $(LM)vectors.h

.C.o:
		g++ -c $(CFLAGS) $(INC) $<

clean:
		rm -f core *~ *.o

distclean:	clean
		rm -f pictures/*.xwd pictures/*.png

dep:
		g++ $(INC) -M *.C > .depend

# include a dependency file if one exists

ifeq (.depend,$(wildcard .depend))
include .depend
endif









