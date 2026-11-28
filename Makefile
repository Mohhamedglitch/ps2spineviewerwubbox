# Needs ps2dev (ps2sdk + gsKit): https://github.com/ps2dev/ps2dev  (docker: ps2dev/ps2dev)
EE_BIN  = spineviewer.elf
EE_OBJS = src/main.o src/spine.o
EE_INCS += -Isrc -I$(PS2DEV)/gsKit/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib
EE_LIBS = -lgskit -ldmakit -lpad -lpatches -lc -lm -lkernel
all: $(EE_BIN)
clean:
	rm -f $(EE_BIN) src/*.o
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
