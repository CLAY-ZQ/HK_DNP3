/**********************************************************************
* FileName:                    uart.c
*
* Hardware:                    NR1101-3
*                              
* Description:                 串口链路层
*                              
* Author:                      Fengyadong, Nari-Relays
*                              
* History:                     07.9.20
*                              
* Version:                     2.0
*
* Rev History:  
*       <Author>        <Data>        <Version>        <Description>
*     ZhangHongbo      2006/11/11       2.00             Created
*     LiDewen          2012/01/10                        把103和modbus部分都取消，仅剩dnp，但是暂时不用串口
**********************************************************************/

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>

#include "uapcslave.h"
#include "HMISub.h"
#include "uart.h"

#include "Dnp30Map.h"

struct UART uart[MAX_RS485];

// 如果波特率或者通信规约发生变化，重新初始化串口
#if defined(OMAP_CPU_TYPE) || defined(P1010_CPU_TYPE)
static int uartSet(struct UART *dp)
{
    RS485_SET_ARG arg;
    struct timespec lv_elapse_time;

    // 根据定值参数初始化串口
    if(dp->com_fd < 0)
    {    
        // 等待500ms后打开
        lv_elapse_time.tv_sec  = 0;
        lv_elapse_time.tv_nsec = 500000000;
        nanosleep(&lv_elapse_time, NULL);
        dp->com_fd = open(dp->port_name,O_RDWR);
        
		if(dp->com_fd < 0)
	    {
	        perror("DNP30 uart.c open()");
	        return -1;
	    }
        dp->wr_fd  = dp->com_fd;// 对于RS485A,RS485B而言,读写fd为相同的
    }
    
    if((dp->com_fd)&&((dp->baudrate != dp->last_baudrate) || (dp->protocol != dp->last_protocol)))
    {
    	dp->last_baudrate=dp->baudrate;
    	dp->last_protocol=dp->protocol;
    	arg.baud_rate = dp->baudrate;
	    arg.parity=0;
    	if(ioctl(dp->com_fd, 0x6503, &arg) < 0)
    	{
    		printf("ioctl(0x6503) failed!\n");
    		return -1;
    	}
    }
    return 0;
}

#else
static int uartSet(struct UART *dp)
{    
    struct termios port_ts;
    struct timespec lv_elapse_time;

    if((dp->baudrate == dp->last_baudrate) && (dp->protocol == dp->last_protocol)) return 0;
    dp->last_baudrate=dp->baudrate;
    dp->last_protocol=dp->protocol;

    // 等待500ms后打开
    lv_elapse_time.tv_sec  = 0;
    lv_elapse_time.tv_nsec = 500000000;
    nanosleep(&lv_elapse_time, NULL);

    // 根据定值参数初始化串口
    // if     (dp->dnp == &dnp[MAXCONSOLE+RS485A]) port_name = "/dev/ttyS3";    //RS485A
    // else if(dp->dnp == &dnp[MAXCONSOLE+RS485B]) port_name = "/dev/ttyS1";    //RS485B
    // else   return -1;

    // if (dp->com_fd > 0)
    // {
        // close(dp->com_fd);
        // dp->com_fd = -1;
    // }
    dp->com_fd = open(dp->port_name,O_RDWR|O_NOCTTY|O_NDELAY);
    dp->wr_fd  = dp->com_fd;// 对于RS485A,RS485B而言,读写fd为相同的
    if(dp->com_fd < 0)
    {
        perror("DNP30 uart.c open()");
        return -1;
    }

    tcgetattr(dp->com_fd,&port_ts);
    port_ts.c_iflag &= ~(BRKINT|IGNPAR|PARMRK|ISTRIP|INLCR|IGNCR|ICRNL|IUCLC|IXON|IXOFF|IXANY);
    port_ts.c_iflag |= (IGNBRK|INPCK);
    port_ts.c_oflag &= ~(OPOST|OLCUC|ONLCR|OCRNL|ONOCR|ONLRET|OFILL|OFDEL|NLDLY|CRDLY|TABDLY|BSDLY|VTDLY|FFDLY);
    port_ts.c_cflag &= ~(CBAUD|CSIZE|CSTOPB|HUPCL|PARODD|CRTSCTS);
    port_ts.c_cflag |= (convBaud(dp->baudrate)|CS8|CREAD|CLOCAL);
    port_ts.c_lflag &= ~(ISIG|ICANON|ECHO|ECHOE|ECHOK|ECHONL|ECHOCTL|ECHOPRT|ECHOKE|TOSTOP|IEXTEN);
    port_ts.c_lflag |= (NOFLSH);
    port_ts.c_cc[VMIN] = 0;
    port_ts.c_cc[VTIME] = 1;

    port_ts.c_cflag &= ~PARENB;
    
    if(tcsetattr(dp->com_fd,TCSANOW,&port_ts)) perror("DNP30 uart set port attribute error");

    // tcflush() 丢弃要写入 引用的对象,但是尚未传输的数据,或者收到但是尚未读取的数据,取决于 queue_selector 的值:
    // TCIFLUSH: 刷新收到的数据但是不读
    // TCOFLUSH: 刷新写入的数据但是不传送
    // TCIOFLUSH: 同时刷新收到的数据但是不读，并且刷新写入的数据但是不传送
    tcflush(dp->com_fd,TCIOFLUSH);
    return 0;
}
#endif


//--------------------------------------------------------------------------------
//   Function: readUartData
//      Input: FD103 *dp :
//     Output: FD103 *dp :
//     Return: void
//Description: UART接收处理
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//--------------------------------------------------------------------------------
static void readUartData(struct UART *dp)
{
    int i,length,asdu_len;
    Uint16 dst_addr;
    DNP *p_add_dnp = dp->dnp;
    
    length = read(dp->com_fd,dp->buf+dp->rd_cursor,sizeof(dp->buf)-dp->rd_cursor);
    if(length<=0) 
    {
        perror("ERROR uart read");
        return;
    }
    dp->recv_data++;
    writeOutVarVal(&(dp->recv_data));
    
    dp->rd_cursor += length;

    if(dp->protocol != RS485_DNP30)    //增加DNP规约处理
        return;

    while(dp->rd_cursor>=10)
    {
        dst_addr = ( dp->buf[4] | (dp->buf[5]<<8) );
        if( (dp->buf[0]==DNP_SYSNC1) && (dp->buf[1]==DNP_SYSNC2) && (dp->buf[2]>=5) 
            && ( (dst_addr==p_add_dnp->dnp_addr) 
                || (dst_addr==0xFFFD)|| (dst_addr==0xFFFE)|| (dst_addr==0xFFFF) || ((p_add_dnp->self_addr_en)&(dst_addr==0xFFFC)) ) )
        {
            asdu_len = dp->buf[2] - 5;
            asdu_len = asdu_len + 10 + (asdu_len / 16 + ((asdu_len % 16) ? 1 : 0)) * 2;//length of all of data
            if(dp->rd_cursor>=asdu_len)
            {
                if(p_add_dnp->print_rpt==0x55aa)
                {
                   printf("\nDNP PORT %d Receive Frame:\r\n", p_add_dnp->port);
                   for(i=0;i<asdu_len;i++)
						printf("%02x ", dp->buf[i]);
					printf("\r\n");
                }
                if (dnpCrcCheckAndErase(p_add_dnp->dnp_rcv_data.rcv_data.data, (Uint8*)dp->buf)==0)
                {
                    p_add_dnp->dnp_rcv_data.length = dp->buf[2];//用户数据长度L
                    // 如果第一次接收报文，则建立新连接时清除缓存
                    if (p_add_dnp->active == 0)
                    {
                        dnpResetFlag(p_add_dnp);
                        initMapRelatedVar(p_add_dnp);
                        p_add_dnp->active = 1;
                    }
                    dp->timeout = 0;
                    dp->respond_timeout = 0;
                    dnpProcess(p_add_dnp);
                    dp->recv_frame_num++;
                    writeOutVarVal(&(dp->recv_frame_num));
                    dp->rd_cursor -= asdu_len;
                    memmove(dp->buf,dp->buf+asdu_len,dp->rd_cursor);
                }
                else
                {
                    printf("crc error\n");
                    goto Error_Dnp;
                }
            }
            else break;
        }
        else
        {
Error_Dnp:
//                #ifdef DEBUG
                printf("uart dnp unexpected data\n");
                for(i=0;i<dp->rd_cursor;i++)
                {
                    printf("%02x ", dp->buf[i]);
                }
                printf("\r\n");
//                #endif
            if ((dp->buf[0]==DNP_SYSNC1) && (dp->buf[1]==DNP_SYSNC2))
            {
                dp->buf[0] = 0;
                dp->buf[1] = 0;
            }
            else
            {
                dp->buf[0] = 0;
            }
            
            for(i=0;i<dp->rd_cursor;i++)
            {
                if( (dp->buf[i]==DNP_SYSNC1)
                 && (dp->buf[i+1]==DNP_SYSNC2) )
                {
                    memmove(dp->buf,dp->buf+i,dp->rd_cursor-i);
                    break;
                }
            }
            
            if(i>=dp->rd_cursor) dp->rd_cursor=0;
            else dp->rd_cursor -= i;
        }
    }    
    return;
}

// 通信规约定值发生变化时的回调，
int checkUartProtocol()
{
    struct UART *dp;
    int i;
    
    for(i=0;i<MAX_RS485;i++)
    {
        dp = &(uart[i]);
        if(dp->last_protocol!=dp->protocol)
        {
            if(dp->protocol==RS485_DNP30)
            {
                // 打开串口，初始化串口
                uartSet(dp);
                threadpool_add_job(pDnp30->p_thread_pool, DNP_uart_task, dp);            
            }
            dp->dnp->active = 0;
            verifyMap(dp->dnp);
        }
        // dp->last_protocol = dp->protocol;
    }
    return NORMAL_SUCCESS;
}

void newUart(Component* dp)
{
    int i;
    char str[128];
    
    for(i=0;i<MAX_RS485;i++)
    {
        uart[i].dnp        = &app_dnp[i+MAXCONSOLE];        
        uart[i].com_fd     = -1;
        uart[i].last_baudrate = 0xFFFFFFFF;
        uart[i].last_protocol = 0xFF;
        uart[i].respond_timeout = 0;
        uart[i].timeout = 0;
    }
    #if defined(OMAP_CPU_TYPE) || defined(P1010_CPU_TYPE)
    uart[RS485A].port_name = "/dev/rs485_1";
    uart[RS485B].port_name = "/dev/rs485_2";
    #else
    uart[RS485A].port_name = "/dev/ttyS3";
    uart[RS485B].port_name = "/dev/ttyS1";
    #endif
    defineSignalOut(dp,&uart[RS485A].recv_data,        "rs485a_recv_data type=iu level=3");
    defineSignalOut(dp,&uart[RS485A].recv_frame_num,   "rs485a_recv_frame_num type=iu level=3");
    defineSignalOut(dp,&uart[RS485A].send_frame_num,   "rs485a_send_frame_num type=iu level=3");
    defineSignalOut(dp,&uart[RS485B].recv_data,        "rs485b_recv_data type=iu level=3");
    defineSignalOut(dp,&uart[RS485B].recv_frame_num,   "rs485b_recv_frame_num type=iu level=3");
    defineSignalOut(dp,&uart[RS485B].send_frame_num,   "rs485b_send_frame_num type=iu level=3");

    defineParameter(dp,&(uart[RS485A].baudrate),"portA_baudrate type=il unit=bps default=1 list=4800 9600 19200 38400 57600 115200 option=1");
    // defineParameterWithCallback(dp,&(uart[RS485A].protocol),"portA_protocol type=sl default=0 list=IEC103 MODBUS DNP DLT645 备用1 备用2 备用3 备用4 备用5 备用6 option=1",(void *)(protocolCB),&uart[RS485A]);
    defineParameter(dp,&(uart[RS485A].protocol),"portA_protocol type=sl default=0 list=IEC103 MODBUS DNP DLT645 备用1 备用2 备用3 备用4 备用5 备用6 option=1");
    defineParameter(dp,&(uart[RS485A].min_delay_time), "portA_min_delay_time  type=f min=0 max=1.0 option=1 default=0.5 unit=s");
    defineParameter(dp,&(uart[RS485A].max_delay_time), "portA_max_delay_time  type=f min=0 max=1.0 option=1 default=0.5 unit=s");
    defineParameter((Component*)dp,&(uart[RS485A].keep_alive_timeout), "keep_alive_timeout5 type=iu min=0 max=7200 option=1 default=120 unit=s");

    defineParameter(dp,&(uart[RS485B].baudrate), "portB_baudrate type=il unit=bps  default=1 list=4800 9600 19200 38400 57600 115200  option=1");
    // defineParameterWithCallback(dp,&(uart[RS485B].protocol), "portB_protocol type=sl default=0 list=IEC103 MODBUS DNP DLT645 备用1 备用2 备用3 备用4 备用5 备用6 option=1",(void *)(protocolCB),&uart[RS485B]);
    defineParameter(dp,&(uart[RS485B].protocol), "portB_protocol type=sl default=0 list=IEC103 MODBUS DNP DLT645 备用1 备用2 备用3 备用4 备用5 备用6 option=1");
    defineParameter(dp,&(uart[RS485B].min_delay_time), "portB_min_delay_time  type=f min=0 max=1.0 option=1 default=0.5 unit=s");
    defineParameter(dp,&(uart[RS485B].max_delay_time), "portB_max_delay_time  type=f min=0 max=1.0 option=1 default=0.5 unit=s");
    defineParameter((Component*)dp,&(uart[RS485B].keep_alive_timeout), "keep_alive_timeout6 type=iu min=0 max=7200 option=1 default=120 unit=s");
            
    for(i=0;i<MAX_RS485;i++)
    {         
        // Data link retries  配置链路层重试次数
        sprintf(str,"dl_retry%d type=cu min=0 max=15 option=1 default=3",i+1);
        defineParameter((Component*)dp,&(app_dnp[i+MAXCONSOLE].dl_retry),str);

        // Data link time-out, seconds;hidden if dretry set to 0
        sprintf(str,"dl_timeout%d type=cu min=0 max=10 option=1 default=3 unit=s",i+1);
        defineParameter((Component*)dp,&(app_dnp[i+MAXCONSOLE].dl_timeout),str);
    }    

    return;    
}

void uartTimeoutCheck(struct UART *dp)
{
    DNP *p_add_dnp = dp->dnp;
    
    if(p_add_dnp->active==0)
        return;

    // 本地地址、master地址变化后
    if ( (p_add_dnp->dnp_addr != p_add_dnp->dnp_addr_old)
      || (p_add_dnp->master_addr != p_add_dnp->master_addr_old)
      || (p_add_dnp->map_old != p_add_dnp->map_index))
    {
        p_add_dnp->dnp_addr_old = p_add_dnp->dnp_addr;
        p_add_dnp->master_addr_old = p_add_dnp->master_addr;
        p_add_dnp->map_old = p_add_dnp->map_index;
        p_add_dnp->active = 0;
    }
	
	if (p_add_dnp->dl_overtime_cnt > 1)
		dp->timeout = 0;
	else
		dp->timeout++;    
    // 串口超时
    if(dp->timeout > dp->keep_alive_timeout*1000/TIMER_MS)
    {            
        // 当串口超时没有收到数据，则发送 keep-alive message (REQUEST_LINK_STATUS)
        // 超时5次仍然收不到链路状态响应时，则判链路断
        if (dp->respond_timeout <= 5)
        {
            dp->respond_timeout++;
            dp->timeout = 0;
			if (p_add_dnp->dl_retry)
			{
				p_add_dnp->dl_overtime_cnt = p_add_dnp->dl_timeout*1000/TIMER_MS + 2;
				p_add_dnp->dl_retry_cnt = 0;
				p_add_dnp->link_status_req_flag = 1;
			}
            sendMinLengthDnpFrame(p_add_dnp, FUNC_REQ_DLKST|B_PRM);
        }
        else
        {
            DNP_DEBUG("Error: DNP Uart timeout");
            p_add_dnp->active = 0;
            dp->respond_timeout = 0;
        }
    }
}

int HandleUartTimeTask(struct UART *dp)
{
    uartTimeoutCheck(dp);
    HandleTimeTask(dp->dnp);
    return 0;
}

// 处理单个串口DNP连接
void *DNP_uart_task(void* arg)
{
   	Uint8   msg_buf[32];
  	fd_set  readFds;
  	int     width,my_id[10],id_num;
	struct  timeval wait ;
	int     thread_id;
    struct UART *dp = (struct UART *)arg;
    DNP *p_add_dnp = dp->dnp;
    
    thread_id = pthread_self();
    printf("DNP_uart_task:pthread_id = %d\n",thread_id);
	
	if (p_add_dnp->unsol_en)
	{
		dnpResetFlag(p_add_dnp);
		initMapRelatedVar(p_add_dnp);
		p_add_dnp->active = 1;
		sleep(2);
		sendInitUnsResponse(p_add_dnp);
	}

    while(1)
    {               
        if (dp->protocol != RS485_DNP30)
        {
            printf("protocol changed\n");
            close(dp->com_fd);
            dp->com_fd = -1;
            dp->last_baudrate = dp->baudrate;
            dp->last_protocol = dp->protocol;
            verifyMap(p_add_dnp);
            break;
        }
        
        // 波特率发生变化
        uartSet(dp);
        if((dp->com_fd<0)||(dnp_map[p_add_dnp->map_index].exist==0))
        {
            usleep(10*1000);            
            continue;
        }        
        
        wait.tv_sec  = 3 ;
    	wait.tv_usec = 0 ;
        FD_ZERO(&readFds);
        id_num = 0;        
        
        // 网络监听端口
        my_id[id_num] = dp->com_fd;            
        FD_SET(my_id[id_num],&readFds);
        id_num++;
        
        // 定时任务监听端口        
        if(p_add_dnp->active==1)
        {
            my_id[id_num] = p_add_dnp->timer_pipe[0];
            FD_SET(my_id[id_num],&readFds);
            id_num++;
        }
       
        width = sys_my_max(my_id,id_num);
        width++;
                     
        if(select(width,&readFds,NULL,NULL,&wait)==-1) 
        {
            perror("select()");
            usleep(10*1000);
            printf("dnp_task[%d] select error.\n",p_add_dnp->port);
            continue;
        } 	
        if(FD_ISSET(dp->com_fd,&readFds)) 
        {
            readUartData(dp);
        }
        
        if((p_add_dnp->active==1)&&(FD_ISSET(p_add_dnp->timer_pipe[0],&readFds)))
        {
            read(p_add_dnp->timer_pipe[0],msg_buf,1);
            switch(msg_buf[0])
            {
            case MSG_TIME_TASK:
                HandleUartTimeTask(dp);
                break;
            case MSG_CLOSE_SOCKET:
            default:
                break;
            }
        }
    }
    return NULL;
}
