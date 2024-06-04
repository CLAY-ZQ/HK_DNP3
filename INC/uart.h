#ifndef _uart_h
#define _uart_h

#include "enums.h"
#include "Dnp30.h"
#include "AppDnp.h"

// PSC1--/dev/ttyS0 PRT
// PSC3--/dev/ttyS1 485B
// PSC4--/dev/ttyS2 DBG
// PSC5--/dev/ttyS3 485A
// PSC6--/dev/ttyS4 LCD
#define RS485A                     0                        // 后台通信A口
#define RS485B                     1                        // 后台通信B口

#define MAX_RS485     2

#define RS485_103                  0
#define RS485_MODBUS               1						// old is RS485_LFP
#define RS485_DNP30                2                        // 单独进程
#define RS485_DLT645               3                        // 单独进程
#define RS485_MODBUS_DOWNWARD      9                        // 单独进程，原来是3，改为9
#define UART_BREAK_TIME            30                       // 30s 串口断开超时时间


typedef struct
{
    Uint32 baud_rate;
    Uint32 parity;   	  // 0:no parity, 1:odd parity, 2:even parity
}RS485_SET_ARG;


struct UART
{
    DNP*    dnp;
    int     com_fd;              // 打开通讯串口返回的文件描述符,读入
    int     wr_fd;               // 打开通讯串口返回的文件描述符,写出
    int     timeout;
    Uint8   com_addr;
    Uint32  baudrate;
    Uint32  last_baudrate;
    float   min_delay_time;         // 485口读写转换延时时间，单位s
    float   max_delay_time;         // 485口读写转换延时时间，单位s
    Uint16 keep_alive_timeout;
    Uint32  protocol;
    Uint32  last_protocol;
    Uint32  has_data;
    Uint16  recv_data,recv_frame_num,send_frame_num,recv_addr_num;  //通讯口通讯状态

    // 串口链路层
    int     rd_cursor;
    Uint8  buf[MAX_FD103_BUF_LEN];
    Uint8  send_buf[400];
    int    send_length;
    Uint8  fcb;
    char *port_name;
    int respond_timeout;
};
extern struct UART uart[];

extern void newUart(Component* dp);
extern int initUart();


//DNP调用UART结构体函数声明
extern void uartTimeoutCheck();
extern void uartSetTimeTask();
extern void *DNP_uart_task(void* arg);
extern int checkUartProtocol();

#endif


