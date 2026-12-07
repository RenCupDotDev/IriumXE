TARGET = IriumXE
EXTRA_TARGETS = EBOOT.PBP
OBJS   = main.o ui.o fs.o plugins.o apps.o editor.o gu.o input.o home.o

LIBS = -lpspgu -lpspdisplay -lpspge -lpspctrl
PSP_EBOOT_TITLE = IriumXE
PSP_EBOOT_ICON  = ICON0.PNG
PSP_EBOOT_PIC1  = PIC1.PNG
# PSP_EBOOT_PIC0  = PIC0.PNG
# PSP_EBOOT_SND0  = SND0.AT3
PSP_FW_VERSION  = 660
BUILD_PRX       = 1

PSPSDK ?= $(shell psp-config --pspsdk-path)

include $(PSPSDK)/lib/build.mak
