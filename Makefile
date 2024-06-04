# make file

.EXPORT_ALL_VARIABLES:
GCCDIR    = C:/Xilinx/SDK/2015.2/gnu/arm/nt
PREX    = $(GCCDIR)/bin/arm-xilinx-linux-gnueabi
AR      = $(PREX)-ar
CC      = $(PREX)-gcc

OBJ_DIR = ./obj
SYS_DIR = ../../../rtpd.sys.src
RTPD_APP_DIR := ../../../rtpd.app
COM_APP_DIR := $(RTPD_APP_DIR)/com_app
EN_STRICT_MODE = 0

#================================================================
# USER difine CFLAGS
CFLAGS_USER =

# Compile CFLAGS
CFLAGS  = -mcpu=cortex-a9 -Wall -Os -Dlinux -DLINUX -D__linux__ -Dunix -fno-builtin
CFLAGS += -DEMBED  -D OMAP_CPU_TYPE -D DRA62X_CPU_TYPE -fno-strict-aliasing
CFLAGS += -I ./INC -I ../iec103/hmicom/INC -I ../slave/INC -I ../print/INC
CFLAGS += -I $(SYS_DIR)/sys-inc -I $(SYS_DIR)/common_zynq_arm/inc -I $(SYS_DIR)/common_mpc5200/include  -I $(COM_APP_DIR)

#开启严格模式
ifeq ($(EN_STRICT_MODE), 1)
CFLAGS += -Wall -Wextra -Werror -Wno-unused-variable -Wno-unused-function -D_DEFAULT_SOURCE
endif

#================================================================
# PREREQUSITE for all objs define
COMPILE_PREREQUSITE_FOR_ALL =../print/INC/PrintExtern.h \
                             ../slave/INC/EventExtern.h \
                             ../slave/INC/WaveExtern.h \
                             ./INC/*.h \
                             ../iec103/hmicom/INC/*.h \
                             $(SYS_DIR)/sys-inc/*.h \
                             $(COM_APP_DIR)/*.h \
                             $(SYS_DIR)/common_zynq_arm/inc/*.h \
                             $(SYS_DIR)/common_mpc5200/include/*.h 

LDFLAGS = -L$(SYS_DIR)/common_zynq_arm/lib -lpthread -lm

EXEC    = $(SYS_DIR)/common_zynq_arm/binary/DNP30

STATIC_LIBS := $(SYS_DIR)/common_zynq_arm/lib/libzlog.a


#com_app
COM_APP_SRCS := $(wildcard $(COM_APP_DIR)/*.c)     #获取目录下全部C文件
COM_APP_OBJS := $(patsubst $(COM_APP_DIR)/%.c, $(COM_APP_DIR)/%.o, $(COM_APP_SRCS)) #将 COM_APP_DIR/xxx.c 转换为 COM_APP_DIR/xxx.o


OBJS    = $(OBJ_DIR)/AppInit.o\
          $(OBJ_DIR)/Dnp30.o\
          $(OBJ_DIR)/Dnp30Function.o\
          $(OBJ_DIR)/Dnp30Map.o\
          $(OBJ_DIR)/SockDnp.o\
          $(OBJ_DIR)/Dnp30Process.o\
          $(OBJ_DIR)/uart.o\
          $(OBJ_DIR)/listbuf.o\
          $(OBJ_DIR)/fd103.o\
          $(OBJ_DIR)/threadpool.o\
          $(OBJ_DIR)/HMISub.o \
          $(OBJ_DIR)/Ethernet.o \
          $(OBJ_DIR)/netManager.o \
          $(OBJ_DIR)/adlist.o \
          $(OBJ_DIR)/sys_monitor.o \
          $(OBJ_DIR)/dnp_sync.o \
          $(OBJ_DIR)/log.o \
          $(OBJ_DIR)/dnputil.o \
          $(SYS_DIR)/common_zynq_arm/lib/SRAMManager.lib \
          $(SYS_DIR)/common_zynq_arm/lib/otherslave.lib

all: $(EXEC)

$(EXEC) : $(OBJS) $(COM_APP_OBJS)
	$(CC) -o $(EXEC) $(OBJS) $(COM_APP_OBJS) $(LDFLAGS) 

$(OBJ_DIR)/AppInit.o : ./SRC/AppInit.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/AppInit.c -o $(OBJ_DIR)/AppInit.o
    
$(OBJ_DIR)/Dnp30.o : ./SRC/Dnp30.c ./SRC/Dnp30Init.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/Dnp30.c -o $(OBJ_DIR)/Dnp30.o

$(OBJ_DIR)/Dnp30Function.o : ./SRC/Dnp30Function.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/Dnp30Function.c -o $(OBJ_DIR)/Dnp30Function.o
    
$(OBJ_DIR)/Dnp30Process.o : ./SRC/Dnp30Process.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/Dnp30Process.c -o $(OBJ_DIR)/Dnp30Process.o
    
$(OBJ_DIR)/Dnp30Map.o : ./SRC/Dnp30Map.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/Dnp30Map.c -o $(OBJ_DIR)/Dnp30Map.o    
    
$(OBJ_DIR)/SockDnp.o : ./SRC/SockDnp.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/SockDnp.c -o $(OBJ_DIR)/SockDnp.o

$(OBJ_DIR)/uart.o : ./SRC/uart.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/uart.c -o $(OBJ_DIR)/uart.o

$(OBJ_DIR)/listbuf.o : ./SRC/listbuf.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/listbuf.c -o $(OBJ_DIR)/listbuf.o

$(OBJ_DIR)/fd103.o : ./SRC/fd103.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/fd103.c -o $(OBJ_DIR)/fd103.o
    
$(OBJ_DIR)/threadpool.o : ./SRC/threadpool.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/threadpool.c -o $(OBJ_DIR)/threadpool.o

$(OBJ_DIR)/netManager.o : ./SRC/netManager.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/netManager.c -o $(OBJ_DIR)/netManager.o

$(OBJ_DIR)/adlist.o : ./SRC/adlist.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/adlist.c -o $(OBJ_DIR)/adlist.o

# $(OBJ_DIR)/netDetect.o : ./SRC/netDetect.c $(COMPILE_PREREQUSITE_FOR_ALL)
# 	$(CC) $(CFLAGS) -c ./SRC/netDetect.c -o $(OBJ_DIR)/netDetect.o

$(OBJ_DIR)/sys_monitor.o : ./SRC/sys_monitor.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/sys_monitor.c -o $(OBJ_DIR)/sys_monitor.o

$(OBJ_DIR)/dnp_sync.o : ./SRC/dnp_sync.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/dnp_sync.c -o $(OBJ_DIR)/dnp_sync.o

$(OBJ_DIR)/log.o : ./SRC/log.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/log.c -o $(OBJ_DIR)/log.o

$(OBJ_DIR)/dnputil.o : ./SRC/dnputil.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ./SRC/dnputil.c -o $(OBJ_DIR)/dnputil.o

$(OBJ_DIR)/HMISub.o : ../iec103/hmicom/SRC/HMISub.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ../iec103/hmicom/SRC/HMISub.c -o $(OBJ_DIR)/HMISub.o

$(OBJ_DIR)/Ethernet.o : ../iec103/hmicom/SRC/Ethernet.c $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS) -c ../iec103/hmicom/SRC/Ethernet.c -o $(OBJ_DIR)/Ethernet.o

$(COM_APP_DIR)/%.o: $(COM_APP_DIR)/%.c  $(COMPILE_PREREQUSITE_FOR_ALL)
	$(CC) $(CFLAGS)  -c $< -o $@ 

clean:
	rm -f $(EXEC) $(OBJ_DIR)/*.o
