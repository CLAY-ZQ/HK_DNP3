/***************************************************************************
                          sock.c  -  description
                             -------------------
    begin                : 2007-9-19
    copyright            : (C) 2007 by Nari-Relays, FengYadong
    email                : fengyd@nari-relays.com
 ***************************************************************************/
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>  
#include <sys/errno.h>
#include <assert.h>
#include <time.h>
#include <fcntl.h>
#include <semaphore.h>
#include <pthread.h>
#include <stdio.h>
#include <arpa/inet.h>

#include "fd103.h"
#include "listbuf.h"
#include "Dnp30.h"
#include "SockDnp.h"
#include "uapcslave.h"
#include "Dnp30Map.h"
#include "Dnp30Process.h"
#include "netDetect.h"
#include "log.h"


static int dnp_tcplistensock = -1;
struct  CONSOLE tcp_console[MAXCONSOLE];
static int keepAlive = 1;           // 启用保活机制的开关（1表示启用）
static int keepIdle = 5;            // 连接空闲多久后开始发送保活探测包（单位：秒）
static int keepInterval = 5;        // 保活探测包之间的时间间隔（单位：秒
static int keepCount = 30;           // 最大保活探测次数（超过次数则认为连接断开）

//local funcation
/**
 * @brief   Check whether the client IP address is valid
 * @param   The specified client IP address table
 * @param   IP address of the client
 * @return  Return 0 if the remote IP address is valid, -1 if not
 */
static int isValideRemoteAddr(const Uint32 *remoteAddrList, const Uint32 clientAddr);
/**
 * @brief   Compare the new remote IP address table with the old remote IP address table
 * @param   New remote ip address table
 * @param   Old remote ip address table
 * @return  Remote IP address comparison, the same return 0, different return -1
 */
static int remoteAddrListCmp(const Uint32 *newRemoteAddrList, const Uint32 *oldRemoteAddrList);
/**
 * @brief   Synchronization the new remote IP address table with the old remote IP address table
 * @param   New remote ip address table
 * @param   Old remote ip address table
 */
void syncRemobeAddrList(Uint32 *newRemoteAddrList, Uint32 *oldRemoteAddrList);


// /**
//  * @brief   注册dnp连接
//  */
// static void SockDnp_registerDnpConn(DNP30 *dp, DNP *conn);

// /**
//  * @brief   注销dnp连接
//  */
// static void SockDnp_unregisterDnpConn(DNP30 *dp, DNP *conn);


/**
 * @brief   通过读方式清空socket缓冲区数据
 */
static void clearSocketBuffer(int fd);


int dnpListenTcp(Uint16 port, int *dnp_tcplistensock)
{
    struct sockaddr_in server;
    int i;

    if((*dnp_tcplistensock = socket(AF_INET,SOCK_STREAM,0)) < 0)
    {
        TRACE_NET("dnpListenTcp socket()");
        return 0;
    }
    
    i = 1;
    if(setsockopt(*dnp_tcplistensock,SOL_SOCKET,SO_REUSEADDR,&i,sizeof(i)) <0 )
    {
        TRACE_NET("dnpListenTcp setsockopt()");
        return 0;
    }
    
    //为监听套接字启用 TCP 保活机制
    setsockopt(*dnp_tcplistensock, SOL_SOCKET, SO_KEEPALIVE, (void*)&keepAlive, sizeof(keepAlive)); 
    //设置连接空闲多久后开始发送保活探测包（此处希望设置为 5 秒）
    setsockopt(*dnp_tcplistensock, IPPROTO_TCP, TCP_KEEPIDLE, (void*)&keepIdle, sizeof(keepIdle));
    //设置两次保活探测包之间的时间间隔（此处希望设置为 5 秒）。
    setsockopt(*dnp_tcplistensock, IPPROTO_TCP, TCP_KEEPINTVL, (void*)&keepInterval, sizeof(keepInterval));
    //设置最大保活探测次数（此处希望设置为 3 次，若 3 次都无响应则认为连接断开）。
    setsockopt(*dnp_tcplistensock, IPPROTO_TCP, TCP_KEEPCNT, (void*)&keepCount, sizeof(keepCount));
    
    memset(&server,0,sizeof(server));
    server.sin_family      = AF_INET;
    // server.sin_port        = htons(pDnp30->dnp_tcp_port_number);
    server.sin_port = htons(port);
    server.sin_addr.s_addr = htonl(INADDR_ANY);

    if(bind(*dnp_tcplistensock,(struct sockaddr *)&server,sizeof(server))<0)
    {
        TRACE_NET("dnpListenTcp bind() fail");
        return 0;
    }

    i = fcntl(*dnp_tcplistensock,F_GETFL,0);
    if (i==-1)
    {
        TRACE_NET("DNP SYS: dnp_tcplistensock fcntl()");
        return 0;
    }
    if (fcntl(*dnp_tcplistensock,F_SETFL,i|O_NONBLOCK) == -1)
    {
        TRACE_NET("DNP SYS: dnp_tcplistensock fcntl()");
        return 0;
    }

    if(listen(*dnp_tcplistensock,MAXCONSOLE) < 0)
    {
        TRACE_NET("dnpListenTcp listen()");
        return 0;
    }

    return 1;
}

void dnpRestartSocket(void)
{
    int dnp_tcplistensock;
    int i;
    for ( i = 0; i < 4; i++)
    {
        /* code */
        dnp_tcplistensock = pDnp30->dnp_listen_sock[i];
        if (dnp_tcplistensock > 0)
        {
            close(dnp_tcplistensock);
            delFd103Node(dnp_tcplistensock);
        }
    }
    initNetDnp();
    return;    
}


static void dnpAcceptTcpClient(FD103 *dp)
{
    struct  sockaddr_in addr;
    int     addrlength;
    int     i,conn,fd_status; 
    Uint32  remote_addr;
    struct CONSOLE*    p_console;
    int error_flag=0;
    int dnp_tcplistensock = *(int*)(dp->arg);
    TRACE_NET("dnp_tcplistensock [%u]", dnp_tcplistensock);
    int master_index = -1;  //主站索引
    for ( i = 0; i < 4; i++)
    {
        if(dnp_tcplistensock == pDnp30->dnp_listen_sock[i])
        {
            master_index = i;
            break;
        }
    }
    if(master_index == -1)
    {
        TRACE_NET("tcp listern socket error");
        return;
    }
    TRACE_NET("master [%u]", master_index);

    addrlength = sizeof(struct sockaddr_in);
    conn = accept(dnp_tcplistensock,(struct sockaddr*)&addr,(socklen_t *)&addrlength);
    if (conn<0)
    {
        TRACE_NET("accept()");        
        dnpRestartSocket();        
        return;
    }

    setsockopt(conn, SOL_SOCKET, SO_KEEPALIVE, (void*)&keepAlive, sizeof(keepAlive));
    setsockopt(conn, IPPROTO_TCP, TCP_KEEPIDLE, (void*)keepIdle, sizeof(keepIdle));
    setsockopt(conn, IPPROTO_TCP, TCP_KEEPINTVL, (void*)keepInterval, sizeof(keepInterval));
    setsockopt(conn, IPPROTO_TCP, TCP_KEEPCNT, (void*)keepCount, sizeof(keepCount));

    fd_status = fcntl(conn,F_GETFL,0);
    if (fd_status==-1)
    {
        TRACE_NET("DNP SYS: dnpAcceptTcpClient fcntl(F_GETFL)");
        close(conn);
        return;
    }
    if (fcntl(conn,F_SETFL,fd_status|O_NONBLOCK) == -1)
    {
        TRACE_NET("DNP SYS: dnpAcceptTcpClient fcntl(F_SETFL)");
        close(conn);
        return;
    }
                
    remote_addr = htonl(addr.sin_addr.s_addr);
    //主站连接
    log_warn("DNP3 master (ip=%d.%d.%d.%d) connected \n",(Uint8)(remote_addr>>24),(Uint8)(remote_addr>>16),(Uint8)(remote_addr>>8),(Uint8)(remote_addr));
    
    Uint16 console_index = master_index * 4;
    Uint16 console_max = master_index * 4 + 4;
    for(;console_index<console_max;console_index++)
    {
        p_console = &(tcp_console[console_index]);
        if(p_console->dnp->session_en==0)
            continue;
        // send socket to console  
        TRACE_NET("master (ip=%d.%d.%d.%d)\n",(Uint8)(p_console->dnp->master_ip>>24),
                                           (Uint8)(p_console->dnp->master_ip>>16),
                                           (Uint8)(p_console->dnp->master_ip>>8),
                                           (Uint8)(p_console->dnp->master_ip));
        if(p_console->dnp->master_ip==remote_addr)  //(idx = isValideRemoteAddr(p_console->dnp->master_ip, remote_addr)) != -1
        {
            if(dnp_map[p_console->dnp->map_index].exist==0)
            {
                TRACE_NET("dnp cfg file:%d not exist\n",p_console->dnp->map_index);
                error_flag = 0x01; 
                break;
            }
            
            if(p_console->dnp->active == 1)
            {
                log_warn("The DNP3 master station is connected, close the old connection(ip=%d.%d.%d.%d)\n",(Uint8)(remote_addr>>24),(Uint8)(remote_addr>>16),(Uint8)(remote_addr>>8),(Uint8)(remote_addr));
                error_flag = 0x02; 
                //delDNPActionConnection(pDnp30->active_dnp_connection, p_console->connected_tm); //从DNP活动链表中删除
                dnpCloseTcpConsole(p_console);
                goto __ERR;
            }
            log_warn("New Connect, active console [%u] master_addr[%u] outstation_addr[%u]\n",console_index,
                                                                                    tcp_console[console_index].dnp->master_addr,
                                                                                 tcp_console[console_index].dnp->dnp_addr);
            tcp_console[console_index].fd = conn;
            tcp_console[console_index].dnp->console_index = console_index;
            tcp_console[console_index].remote_addr = remote_addr;
            pDnp30->g_conn_seq ++;
            pDnp30->g_conn_num ++;
            tcp_console[console_index].dnp->conn_seq = pDnp30->g_conn_seq;
            TRACE_NET("threadpool queue num = %d", pDnp30->p_thread_pool->queue_cur_num);
            threadpool_add_job(pDnp30->p_thread_pool,DNP_net_task,&(tcp_console[console_index]));
            break;
        }
    }

__ERR:
    if((console_index==console_max)||(error_flag != 0))
    {
        TRACE_NET("console is full or ip is not in list, error_flag:%d\n", error_flag);
        close(conn);
    }
    return;
}


void dnpCloseTcpConsole(struct CONSOLE *dp)
{
    int i;
    dp->dnp->active = 0;
    if(dp->fd != -1)
    {
        // dnpSyncEventToConsole(dp->dnp);
        log_warn("Close Connected, DNP3 master (ip=%d.%d.%d.%d) connected \n",(Uint8)(dp->remote_addr>>24),
                                                                                    (Uint8)(dp->remote_addr>>16),
                                                                                    (Uint8)(dp->remote_addr>>8),
                                                                                    (Uint8)(dp->remote_addr));
        close(dp->fd);
        pDnp30->g_conn_num --;
        dp->fd = -1;
    }
    return;
}

void dnpCloseTcpListen(void)
{
    int dnp_tcplistensock;
    int i;
    for ( i = 0; i < 4; i++)
    {
        /* code */
        dnp_tcplistensock = pDnp30->dnp_listen_sock[i];
        if (dnp_tcplistensock)
        {
            TRACE_NET("close dnp listen socket [sock = %d]", dnp_tcplistensock);
            close(dnp_tcplistensock);
            delFd103Node(dnp_tcplistensock);
            delFdNode(dnp_tcplistensock);
        }
    }
}

static int dnpSendTcpFrame(struct CONSOLE *console, char *asdu, int length)
{
    int32 lv_resend_times;
    int32 lv_client_send_length;
    char const *lv_client_p_msg;
    struct timespec lv_elapse_time;
    struct DNP_TCPMSG msg;
    int ret,errsv;
    
    if(console==NULL)
    {
        TRACE_NET("dnpSendTcpFrame, console == NULL");
        return -1;
    }

    memcpy(msg.data,asdu,length);
    
    // �ط���������
    lv_resend_times = 0;

    // ��ʼ�����ͳ��ȼ�����ָ��
    lv_client_send_length = length;
    lv_client_p_msg = (char const *)&msg;

    do
    {
        if((console != NULL) && (console->fd>0) )
        {
            ret = write(console->fd, lv_client_p_msg, lv_client_send_length);
            
            if (ret <= 0)
            {
                errsv = errno;
                TRACE_NET("dnpSendTcpFrame 0");
                if (console != NULL)
                {
                    TRACE_NET("console[%d]:", console->dnp->port);
                    if ( (ECONNRESET == errsv) || (EPIPE == errsv) )
                    {
                        TRACE_EXCEPTION_PRINT("encounter ECONNRESET or EPIPE (errno=%d), close the connection", errsv);
                        console->dnp->active = 0;
                        return -1;
                    }
                    else if (lv_resend_times > MAX_TCP_RESEND_TIMES)
                    {
                        TRACE_EXCEPTION_PRINT("resend times=%ld > MAX_TCP_RESEND_TIMES, close the connection", lv_resend_times);
                        console->dnp->active = 0;
                        return -1;
                    }
                    else
                    {                
                        TRACE_EXCEPTION("resend_times=%ld", lv_resend_times);
                        // �ȴ�100ms���ط�
                        lv_elapse_time.tv_sec  = 0;
                        lv_elapse_time.tv_nsec = 100000000;
                        nanosleep(&lv_elapse_time, NULL);
                        lv_resend_times++;// 
                    }
                }
                else
                {
                    TRACE_EXCEPTION("console has been closed");
                    return -1;
                }
            }
            else
            {
                lv_client_send_length -= ret;
                if (lv_client_send_length > 0)
                {
                    lv_client_p_msg += ret;
            
                    // �ȴ�100ms���ط�
                    lv_elapse_time.tv_sec  = 0;
                    lv_elapse_time.tv_nsec = 100000000;
                    nanosleep(&lv_elapse_time, NULL);
                    lv_resend_times = 0;// �ط�������0
                }
            }
        }
    } while (lv_client_send_length > 0);

    return NORMAL_SUCCESS;
}

int dnpTcpReadMessage(struct CONSOLE *dp)
{
    int i,length,asdu_len;
    Uint16 dst_addr;
    DNP *p_add_dnp = dp->dnp;
    //判断接收缓冲区是否满了,如果满了则复位缓冲区，并不做处理。
    if (dp->rd_cursor >= MAX_FD103_BUF_LEN)
    {
        TRACE_NET("receive_buffer is full");
        dp->rd_cursor = 0;
        return NORMAL_SUCCESS;
    }
    //判断文件描述符是否有效
    if (dp->fd <= 0)
    {
        TRACE_NET("error fd <= 0");
        return NORMAL_ERROR;
    }

    TRACE_NET("dp->rd_cursor = %d  cur state [%u]", dp->rd_cursor, p_add_dnp->cur_state);

    length = read(dp->fd,dp->buf+dp->rd_cursor,sizeof(dp->buf)-dp->rd_cursor);
    if(length>0)       
    {
        TRACE_NET("RECV: [length = %d  dp->rd_cursor = %d]", length, dp->rd_cursor);
        dp->rd_cursor += length;
        //判断接收数据是否溢出缓冲区
        if (dp->rd_cursor >= MAX_FD103_BUF_LEN)
        {
            TRACE_NET("receive_buffer is full");
            dp->rd_cursor = 0;
            return NORMAL_SUCCESS;
        }
        //不带用户数据最短报文长度为10个字节
        while(dp->rd_cursor>=10)
        {
            //获取请求报文中链路层从站地址
            dst_addr = ( dp->buf[4] | (dp->buf[5]<<8) );    

            //判断请求报文帧头、数据长度、从站链路地址是否正确
            if( (dp->buf[0]==DNP_SYSNC1) && (dp->buf[1]==DNP_SYSNC2) && (dp->buf[2]>=5) 
				&& ( (dst_addr==p_add_dnp->dnp_addr) 
				    || (dst_addr==0xFFFD)|| (dst_addr==0xFFFE)|| (dst_addr==0xFFFF) || ((p_add_dnp->self_addr_en)&(dst_addr==0xFFFC)) ) )
            {
                //计算出完整一帧报文长度【从报文头开始】
                asdu_len = dp->buf[2] - 5;  //报文长度字节是链路层控制字+目的地址+源地址，一起5个字节。帧头长度不计算长度字段内。
                asdu_len = asdu_len + 10 + (asdu_len / 16 + ((asdu_len % 16) ? 1 : 0)) * 2;//length of all of data

                //判断读取的数据是都大于或等于计算出的报文总长度
                if(dp->rd_cursor>=asdu_len)
                {
                    if(p_add_dnp->print_rpt==0x55aa)
                    {
                       TRACE_NET("\nDNP PORT %d Receive Frame:\r\n",p_add_dnp->port);
                       for(i=0;i<asdu_len;i++)
                            printf("%02x ", dp->buf[i]);
                        TRACE_NET("\r\n");
					}   

                    //从原始报文中去除CRC校验码
                    if (dnpCrcCheckAndErase(p_add_dnp->dnp_rcv_data.rcv_data.data, (Uint8*)dp->buf)==0)
                    {
                        p_add_dnp->dnp_rcv_data.length = dp->buf[2];    //获取数据长度
                        dp->tcp_timeout = 0;
                        dp->respond_timeout = 0;
                        dnpProcess(p_add_dnp);          //开始处理报文   

                        //移动缓冲区指针，准备接收下一帧报文
                        if (dp->rd_cursor >= asdu_len) 
                        {
                            dp->rd_cursor -= asdu_len;
                            memmove(dp->buf,dp->buf+asdu_len,dp->rd_cursor);
                        }
                    }
                    else
                    {
                        TRACE_NET("crc error\n");
                        goto Error_Dnp;
                    }
                }
                else break;
            }
            else
            {
Error_Dnp:
                //下行报文异常处理
                TRACE_NET("socket dnp unexpected data\n");
                for(i=0;i<dp->rd_cursor;i++)
                {
                    printf("%02x ", dp->buf[i]);
                }
                printf("\r\n");

                if(dst_addr != p_add_dnp->dnp_addr)
                {
                    log_warn("DST ADDR ERR, CLOSE CONSOLE");
                    dnpCloseTcpConsole(dp);
                    dp->rd_cursor=0;
                }
                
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
    }
    else if(length==0)
    {
        TRACE_NET("dnp_read(), passive close\n");
        return NORMAL_ERROR;
    }
    else if(length<0)
    {
        if(errno!=EINTR)
        {
            TRACE_NET("dnp_read()");
            return NORMAL_ERROR;
        }
    }
    return NORMAL_SUCCESS;
}

void dnpCheckMsgToSend(void)
{
    static char asdu[SOCK_BUFFER_MAX_LENGTH];
    int msg_cnt=0,i;
    int  asdu_len;
    DNP *dp;

    for(i=0;i<MAXCONSOLE;i++)
    {
        dp = tcp_console[i].dnp;
        if( tcp_console[i].dnp->active==1 )
        {
            pthread_mutex_lock(&(dp->msg_send_mutex));
            while(msg_cnt < 20)
            {
                asdu_len = dnpGetAsdu1(dp, asdu);     
                if(asdu_len<=0) break;
                if(dnpSendTcpFrame(&(tcp_console[i]),asdu,asdu_len)<0)
                {
                    pthread_mutex_unlock(&(dp->msg_send_mutex));
                    return;
                }
                msg_cnt++;
                if(msg_cnt==20)
                {
                    pthread_mutex_unlock(&(dp->msg_send_mutex));
                    return;
                }
            }
            pthread_mutex_unlock(&(dp->msg_send_mutex));
        }
    }
}

void  dnpCheckSockActivity(struct CONSOLE *dp)
{
    DNP *p_add_dnp = dp->dnp;

    if(p_add_dnp->active==0)
        return;
        
    if ( (p_add_dnp->dnp_addr != p_add_dnp->dnp_addr_old)
      || (p_add_dnp->master_addr != p_add_dnp->master_addr_old)
      || (p_add_dnp->master_ip != p_add_dnp->master_ip_old)  //remoteAddrListCmp(p_add_dnp->master_ip, p_add_dnp->master_ip_old) != 0 
      || (p_add_dnp->map_old!=p_add_dnp->map_index))
    {
        p_add_dnp->dnp_addr_old = p_add_dnp->dnp_addr;
        p_add_dnp->master_addr_old = p_add_dnp->master_addr;    
        p_add_dnp->master_ip_old = p_add_dnp->master_ip;     
        //syncRemobeAddrList(p_add_dnp->master_ip, p_add_dnp->master_ip_old);   
        p_add_dnp->map_old = p_add_dnp->map_index;
        TRACE_EXCEPTION_PRINT("dnpCheckSockActivity");
        p_add_dnp->active = 0;           
        return;
    }
    
   
    dp->tcp_timeout++;      
    if (dp->tcp_timeout >= (p_add_dnp->tcp_timeout*1000/TIMER_MS))
    {
        log_warn("tcp_timeout=%d,%d,%d\n",dp->dnp->tcp_timeout,dp->dnp->tcp_timeout*1000/TIMER_MS,dp->dnp->port);
        if (dp->respond_timeout==0)
        { 
            dp->respond_timeout++;
            dp->tcp_timeout = 0;
            // sendMinLengthDnpFrame(p_add_dnp, FUNC_REQ_DLKST|B_PRM);
        }
        else
        {
            log_warn("Error: DNP Tcp timeout, console [%d] will be disconnected!\n",dp->dnp->port);
            p_add_dnp->active = 0;
            dp->respond_timeout = 0;
        }
    }
    dnpCheckMsgToSend();
}

int initNetDnp(void)
{
    int i;
    struct CONSOLE *dp;
    DNP *p_add_dnp;

    // pDnp30->dnp_tcp_port_number_old = pDnp30->dnp_tcp_port_number; 
    
#if 0
    if(dnpListenTcp() == 1)
    {
        addFd103Node(dnp_tcplistensock,(void *)dnpAcceptTcpClient,NULL,ACTIVE_NOW);
    }
    else
    {
        if (dnp_tcplistensock > 0) close(dnp_tcplistensock);
        dnp_tcplistensock = -1;
    }
#endif

    for ( i = 0; i < 4; i++)
    {
        /* code */
        TRACE_NET("DNP port number [%u]", pDnp30->dnp_port[i]);
        if(dnpListenTcp(pDnp30->dnp_port[i], &pDnp30->dnp_listen_sock[i]) == 1)
        {
            TRACE_NET("open dnp listen port [%u]", pDnp30->dnp_listen_sock[i]);
            addFd103Node(pDnp30->dnp_listen_sock[i],(void *)dnpAcceptTcpClient,&pDnp30->dnp_listen_sock[i],ACTIVE_NOW);
        }
        else
        {
            if (pDnp30->dnp_listen_sock[i] > 0) close(pDnp30->dnp_listen_sock[i]);
            pDnp30->dnp_listen_sock[i] = -1;
        }
    }
        
    for(i=0;i<MAXCONSOLE;i++)
    {
        dp = &(tcp_console[i]);
        dp->dnp = &(app_dnp[i]);
        p_add_dnp = dp->dnp;
        
        // dp->index = i;
        dp->tcp_timeout = 0;
        dp->respond_timeout = 0;
        p_add_dnp->active = 0;
        p_add_dnp->dl_retry = 0;
    }
    return NORMAL_SUCCESS;
}


void newNetDnp(DNP30 *dp)
{
    int i;
    char str[128];
    DNP *p_add_dnp;
    
    // define socket parameter
    // defineParameter((Component*)dp,&(dp->dnp_tcp_port_number),"dnp_tcp_port_number type=iu min=0 max=65535 option=1 default=20000");
    for ( i = 0; i < 4; i++)
    {
        /* code */
        sprintf(str, "master%d_dnp_port_number type=iu min=0 max=65535 default=20000", i+1);
        defineParameter((Component*)dp,&(dp->dnp_port[i]), str);
    }
    
    int cnt = 0;
    for(i=0;i<MAXCONSOLE;i++)
    {
        p_add_dnp = &(app_dnp[i]);
        sprintf(str,"session%d_en type=b min=0 max=1 option=1 default=1",i+1);
        defineParameterWithCallback((Component*)dp,&(p_add_dnp->session_en), str, (void *)(verifyMap), p_add_dnp);

        //IP address
        sprintf(str,"master%d_ip%d type=n min=0 max=4294967295 option=1 default=0",(i/4)+1, cnt+1);
        defineParameter((Component*)dp,&(p_add_dnp->master_ip), str);
        cnt++;
        if(cnt == 4) cnt = 0;


        // int j;
        // for ( j = 0; j < 4; j++)
        // {
        //     /* code */
        //     sprintf(str,"master%d_ip%d type=n min=0 max=4294967295 option=1 default=0",i+1, j+1);
        //     defineParameter((Component*)dp,&(p_add_dnp->master_ip[j]), str);
        // }
        
        // Send Data Link Heartbeat, seconds, hidden if DNPTR1 set to UDP
        sprintf(str,"tcp_timeout%d type=iu min=0 max=7200 option=1 default=30 unit=s",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->tcp_timeout), str);

        // Data link retries 
        // sprintf(str,"dl_retry%d type=iu min=0 max=15 option=1 default=3",i+1);
        // defineParameter((Component*)dp,&(app_dnp[i].dl_retry),str);

    }
    //对侧IP 主备机同步SOE
    defineParameter((Component *)dp, &(dp->opposite_ip), "opposite_ip type=n min=0 max=4294967295 option=1 default=0");
    
    return;
}


int HandleNetTimeTask(struct CONSOLE *dp)
{    
    dnpCheckSockActivity(dp);
    HandleTimeTask(dp->dnp);
    return NORMAL_SUCCESS;
}


/**
 * @brief   DNP3任务
 */
void *DNP_net_task(void* arg)
{
   	Uint8   msg_buf[32];
  	fd_set  readFds;
  	int     width,my_id[10],id_num;
	struct  timeval wait ;
	int     thread_id;
    int     ret;    
    struct CONSOLE *dp = (struct CONSOLE *)arg;

    TRACE_NET("DNP_net_task created");
    
    if(dp==NULL)
    {
        TRACE_NET("CONSOLE is NULL!\n");
        return NULL;
    }
    DNP *dp_app = dp->dnp; 
    
    thread_id = pthread_self();
    TRACE_NET("DNP_task:pthread_id = %d\n",thread_id);

    //复位标志
    dnpResetFlag(dp_app);    
    initMapRelatedVar(dp_app);                    
       
    dp_app->active = 1;
    
    if (dp_app->rec_init_null_uns_con == 0)
	{
		sleep(2);
        sendInitUnsResponse(dp_app);    //发送突发报文，告诉主站设备状态
	}

    while(1)
    {                   
        if(dp_app->active==0)
        {
            TRACE_EXCEPTION_PRINT("session is not actived\n");
            break;
        }    
        
        wait.tv_sec  = 0 ;
    	wait.tv_usec = 10000 ;
        FD_ZERO(&readFds);
        id_num = 0;        

        my_id[id_num] = dp->fd;            
        FD_SET(my_id[id_num],&readFds);
        id_num++;
        
        my_id[id_num] = dp_app->timer_pipe[0];
        FD_SET(my_id[id_num],&readFds);
        id_num++;
       
        width = sys_my_max(my_id,id_num);
        width++;

        ret = select(width,&readFds,NULL,NULL,&wait);
        
        if(ret==-1) 
        {
            usleep(10*1000);
            TRACE_NET("dnp_task[%d] select error.\n",dp->dnp->port);
            // continue;
            log_warn("dnp_task[%d] select error.\n",dp->dnp->port);
            break;
        }
        else if(ret==0)
        {
            usleep(20*1000);
            // TRACE_NET("dnp_task[%d] select no data.\n",dp->dnp->port);
            continue;
        }

        if(dp_app->session_en==0)
        {
            log_warn("session is disabled\n");
            break;
        }
        else if(FD_ISSET(dp->fd,&readFds)) 
        {
            ret = dnpTcpReadMessage(dp);        //处理接收到的数据
            if(ret==NORMAL_ERROR)
            {
                log_warn("dnpTcpReadMessage failed\n");
                break;
            }
        }

        if((errno == EHOSTUNREACH) || (errno == ENETUNREACH) || (errno == ETIMEDOUT))
        {
            log_warn("Net Error");
            break;
        }
        
        if(FD_ISSET(dp_app->timer_pipe[0],&readFds)) 
        {
            read(dp->dnp->timer_pipe[0],msg_buf,1);
            switch(msg_buf[0])
            {
            case MSG_TIME_TASK:
                //if((pDnp30->master_multi_conn_mode == 0) || (isLastDNPConnection(pDnp30->active_dnp_connection, dp->connected_tm) != -1))
                //{
                    HandleNetTimeTask(dp);  //处理定时器任务
                //}
                break;
            case MSG_CLOSE_SOCKET:
                TRACE_EXCEPTION_PRINT("CLOSE SOCKET");
                dp_app->active = 0;
                break;
            default:
                break;    
            }
        }
        usleep(50000);
    }

    log_warn("DNP Net Task Exit");
    dnpCloseTcpConsole(dp);
    return NULL;
}

static int isValideRemoteAddr(const Uint32 *remoteAddrList, const Uint32 clientAddr)
{
    int addrIdx;

    for (addrIdx = 0; addrIdx < 4; addrIdx++)
    {
        /* code */
        if(remoteAddrList[addrIdx] == clientAddr)
        {
            TRACE_NET("Got a match on the IP address [remoteAddrList = %d] [clientAddr = %d]", remoteAddrList[addrIdx], clientAddr);
            return addrIdx;
        }
    }
    return -1;
}

static int remoteAddrListCmp(const Uint32 *newRemoteAddrList, const Uint32 *oldRemoteAddrList)
{
    //parameter check
    // assert(newRemoteAddrList != NULL);
    // assert(oldRemoteAddrList != NULL);

    int i;
    for ( i = 0; i < 4; i++)
    {
        /* code */
        if(newRemoteAddrList[i] != oldRemoteAddrList[i]) return -1;
    }
    return 0;
}

void syncRemobeAddrList(Uint32 *newRemoteAddrList, Uint32 *oldRemoteAddrList)
{
    //parameter check
    // assert(newRemoteAddrList != NULL);
    // assert(oldRemoteAddrList != NULL);
    TRACE_NET("syncRemobeAddrList");

    int addrIdx;
    for ( addrIdx = 0; addrIdx < 4; addrIdx++)
    {
        /* code */
        oldRemoteAddrList[addrIdx] = newRemoteAddrList[addrIdx];
    }
}

#if 0
static void SockDnp_registerDnpConn(DNP30 *dp, DNP *conn)
{
    if ((dp == NULL) || (conn == NULL))
    {
        return;
    }

    // 声明为"指向void*的指针"，用于存储conn指针
    DNP **value = (DNP**)malloc(sizeof(DNP*));
    if (value == NULL)  
    {
        return;
    }
    // 将conn转换为void*后，存入分配的内存中
    printf("conn addr [0x%x] \n", conn);
    *value = (void*)conn;
    listAddNodeTail(dp->active_dnp_connection, value);
}

static void SockDnp_unregisterDnpConn(DNP30 *dp, DNP *conn)
{
    if ((dp == NULL) || (conn == NULL))
    {
        return;
    }   
    listNode *node;
    listIter *iter = listGetIterator(dp->active_dnp_connection, AL_START_HEAD);
    while (node=listNext(iter))
    {
        /* code */
        DNP **value = (DNP**)node->value;
        printf("value addr [0x%x]  conn addr [0x%x] \n", *value, conn);
        if((*value) == (conn))
        {
            listDelNode(dp->active_dnp_connection, node); break;
        }
    }
    free(iter);
}

int isLastDNPConnection(list *dnp_list, const time_t timestamp)
{
    if(dnp_list == NULL) return -1;

    if(dnp_list->len == 1)
    {
        // TRACE_NET("Only one active connection");
        return 0;
    }

    listNode *node = listLast(dnp_list);    //最后一个节点一定是最新的连接
    time_t *tmp = (time_t *)node->value;
    if((*tmp) == timestamp)
    {
        TRACE_NET("last connectiont timestamp[%u]", timestamp);
        return 0;
    }
    return -1;
}

void addDNPConnectionWithTimestamp(list *dnp_list, const time_t timestamp)
{
    TRACE_NET("add new dnp connection timestamp[%u]", timestamp);
    time_t *ts = (time_t *)calloc(1, sizeof(time_t));
    *ts = timestamp;
    listAddNodeTail(dnp_list, ts);
    TRACE_NET("action conntion number[%u]", dnp_list->len);
}

void delDNPActionConnection(list *dnp_list, const time_t timestamp)
{
    TRACE_NET("del a dnp connection timestamp[%u]", timestamp);

    listIter *iter = listGetIterator(dnp_list, AL_START_HEAD);
    listNode *node;
    time_t *ts;
    while ((node = listNext(iter)))
    {
        /* code */
        ts = (time_t *)node->value;
        if((*ts) == timestamp)
        {
            TRACE_NET("found a dnp connection timestamp[%u]", (*ts));
            listDelNode(dnp_list, node);
        }
    }
    TRACE_NET("action conntion number[%u]", dnp_list->len);
}
#endif

void clearSocketBuffer(int fd)
{
    char buffer[1024];
    while((read(fd, buffer, 1024)) > 0);
}


//clay  主备机SEO同步
#if (ENABLE_SOE_SYNC == 1)
static int serv_sock; 
static struct sockaddr_in serv_addr;
static char message[BUF_SIZE];
static Uint32   soe_sync_frame_ack_cnt = 0;     /**< SOE同步帧确认计数 */
static Uint32   soe_sync_frame_cnt = 0;         /**< SOE同步帧发送计数 */

static int sock_cli;
static struct sockaddr_in serv_addr;
static Uint16 soe_rpt_cur_pos[3];
static bool flag = 0;      //同步标志  
static char cli_rxbuf[BUF_SIZE];
static list *ready_sync_soe_list;       //就绪的SOE链表


static void udp_client_task(void *ctx);
// static int sync_soe_confirm(int sock_fd);


static void udp_server_task(void *ctx)
{
    (void)ctx;
    struct sockaddr_in cli_addr;
    socklen_t cli_len = sizeof(cli_addr);
    int i;
    soe_sync_prot_t *soe;
    char *p;
    int remainer_len; 
    Uint8   sum;  
    TRACE_NET("udp_server_task startup successful");
    list    *plist = NULL;

    while(1) 
    {  
        int n = recvfrom(serv_sock, message, BUF_SIZE, 0, (struct sockaddr*)&cli_addr, &cli_len);
        printf("client info [ip: %s] \n", inet_ntoa(cli_addr.sin_addr));

        flag = 1;
        if(*pDnp30->dev_mode == 1) 
        {
            printf("master >> ");
        }
        else
        {
            printf("slave >> ");
        }
        printf("recv byte [%u] \n", n);
        print_hex(message, n);
        p = message;
        while (((*p) != SOE_SYNC_PROT_HEAD) && (p != NULL) && (n > 0)) //找报文头
        {
            /* code */
            p++;
            n--;
        }
        remainer_len = n;
        char *pitem;
        while (remainer_len > 0)
        {
            /* code */
            soe = (soe_sync_prot_t *)p;
            printf("F: %s L: %u >> TI[%u] \n", __FILE__, __LINE__, soe->TI);
            // if((*pDnp30->dev_mode == 1) && (soe->TI != TI_SYNC_ACK)) 
            // {
            //     printf("Host mode and not ACK \n");
            //     goto NEXT;
            // }
            switch (soe->TI)
            {
            case TI_SOE_SUSPEND: 
            {
                if (soe->channle < MAXCONSOLE)
                {
                    /* code */
                    DNP *dnp = &app_dnp[soe->channle];
                    plist = dnp->suspend_sync_soe_list;
                }
                break;
            }
            case TI_SOE_COMFIRM: 
            {
                if (soe->channle < MAXCONSOLE)
                {
                    /* code */
                    DNP *dnp = &app_dnp[soe->channle];
                    plist = dnp->confirm_sync_soe_list;
                }
                break;
            }
            case TI_SYNC_TIME: 
            {
                long long dnp_time;
                memcpy(&dnp_time, soe->item, sizeof(dnp_time));
                struct timeval write_timeval;
                write_timeval.tv_sec = dnp_time/1000;
                write_timeval.tv_usec = dnp_time%1000;
                TRACE_NET("sec[%u] usec[%u]", write_timeval.tv_sec, write_timeval.tv_usec);
                struct tm *tm_info = localtime(&write_timeval.tv_sec);
                char buffer[80];
                strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", tm_info);
                TRACE_NET("TM [%s]", buffer);
                if(*pDnp30->p_extern_set_time_enable)
                {
                    setSysTimeWithExternTime(&write_timeval);
                    pDnp30->set_time_count++;
                    writeOutVarVal(&(pDnp30->set_time_count));
                }
                goto NEXT;
            }
            case TI_SYNC_ACK:
            {
                // Uint16 dnp_idx = soe->item[0] & 0xff;
                Uint16 dnp_idx = soe->channle & 0xff;
                printf("dnp_idx[%u] \n", dnp_idx);
                if(dnp_idx < MAXCONSOLE)
                {
                    DNP *dnp = &app_dnp[dnp_idx];
                    if (dnp != NULL)
                    {
                        /* code */
                        dnp->last_dnp_trip_addr = pDnp30->p_sram_trip_file->header.rpt_addr;
                        dnp->last_dnp_selfsuperv_addr = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
                        dnp->last_dnp_binchg_addr = pDnp30->p_sram_binchg_file->header.rpt_addr;
                        printf("Synchronize the SOE to the latest \n");
                    }
                }
                goto NEXT;
            }
            default:
                TRACE_NET("TI is error");
                break;
            }
            #if 1
            #if (ENABLE_DEBUG == 1)
            printf("SOE >> type[%u] num[%u] \n", soe->type, soe->num);
            #endif

            pitem = soe->item;
            for ( i = 0; i < soe->num; i++)
            {
                soe_sync_item *item = (soe_sync_item *)calloc(1, sizeof(soe_sync_item));
                memcpy(item, pitem, sizeof(soe_sync_item));
                #if (ENABLE_DEBUG == 1)
                printf("sync soe >> name[%s] index[%u], sec[%u] usec[%u] soe_val[%u] \n", item->soe_name,
                                                                                          item->soe_index,
                                                                                          item->soe_sec,
                                                                                          item->soe_usec,
                                                                                          item->soe_val);
                #endif

                pitem += sizeof(soe_sync_item);
                if(plist->len >= 4096)
                {
                    listEmpty(plist);
                }
                listAddNodeTail(plist, item);
                TRACE_NET("SOE number [%u]", plist->len);
            }
            #endif
NEXT:                                                    
            remainer_len -= soe->len + 3;
            p += soe->len + 3;
        }
    }
    close(serv_sock);
    TRACE_NET("udp_server_task exit");
}


int create_udp_server(DNP30 *dnp30, const Uint16 port)
{
    // 创建UDP socket
    serv_sock = socket(AF_INET, SOCK_DGRAM, 0);
    TRACE_NET("serv_sock = %u", serv_sock);

    // 清零地址结构体
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET; // IPv4
    serv_addr.sin_addr.s_addr = INADDR_ANY; // 任意地址
    serv_addr.sin_port = htons(port); // 端口号

    // 绑定socket到地址
    bind(serv_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
    newThread(0, 30, udp_server_task, dnp30);
    return 0;
}

static void udp_client_task(void *ctx)
{
    (void)ctx;

    struct sockaddr_in srv_addr;
    socklen_t srv_len = sizeof(srv_addr);
    Uint16  rxnum;
    soe_sync_item *item;
    listNode *node;
    char *p;
    Uint16  remainer_len;
    printf("Startup UDP Client Task");

    while (1)
    {
        rxnum = recvfrom(sock_cli, cli_rxbuf, BUF_SIZE, 0, (struct sockaddr*)&srv_addr, &srv_len);
        printf("F: %s L: %d >> process recv [%u] \n", __FILE__,__LINE__, rxnum);
        if(rxnum == 0)
        {
            printf("rxnum[%u] \n", rxnum);
            continue;
        }

        if(*pDnp30->dev_mode == 0) 
        {
            TRACE_NET("my is slave, no processing");
            continue; //只在主机模式下接受主机发送的SOE同步确认报文
        }
        p = cli_rxbuf;
        while (((*p) != SOE_SYNC_PROT_HEAD) && (p != NULL))
        {
            /* code */
            p++;
            rxnum--;
        }
        remainer_len = rxnum;
        while (remainer_len > 0)
        {
            /* code */
            Uint8   TI = *(p + 2);
            TRACE_NET("TI[%u]", TI);
            if(TI == TI_ACK)
            {
                soe_sync_frame_ack_cnt++;   //SOE同步确认+1
            }
            p += 5;
            remainer_len -= 5;
        }
        usleep(500 * 1000);
    }
    close(sock_cli);
}

int create_udp_client(const char *srv_addr, const Uint16 port)
{
    // 创建UDP socket
    sock_cli = socket(AF_INET, SOCK_DGRAM, 0);
    DNP_DEBUG("sock_cli = %u", sock_cli);

    // 设置服务器地址
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = inet_addr(srv_addr); // 服务器地址

    //设置属性
    int flag = fcntl(sock_cli, F_GETFL, 0);
    fcntl(sock_cli , F_SETFL, flag | O_NONBLOCK);   //设置非阻塞

     // 设置超时时间
    struct timeval timeout;
    timeout.tv_sec = 5;  // 超时时间为5秒
    timeout.tv_usec = 0; // 微秒部分设置为0
    if (setsockopt(sock_cli, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("setsockopt failed");
        exit(EXIT_FAILURE);
    }
    return 0;
}

int udp_close(const int socket)
{
    close(socket);
    return 0;
}

void add_to_ready_list(soe_sync_item item)
{
    soe_sync_item *p_item = (soe_sync_item *)calloc(1, sizeof(soe_sync_item));
    if(!p_item) return;

    memcpy(p_item, &item, sizeof(item));
    
    listAddNodeTail(ready_sync_soe_list, p_item);
    TRACE_NET("Add SOE To Ready List num[%u]", ready_sync_soe_list->len);
}

int sync_soe_to_standby(Uint8 ti, Uint8 soe_type, Uint8 channle, Uint8 num, const soe_sync_item item)
{
    char txbuf[128] = {0};
    // TRACE_NET("opposite_ip [%s]", pDnp30->opposite_ip);
    // if(NetIsOk(pDnp30->opposite_ip) != 0) 
    // {
    //     TRACE_NET("The peer device does not exist");
    //     pDnp30->soe_sync_err = 1;
    //     TRACE_NET("soe_sync_err[%u]", pDnp30->soe_sync_err);
    //     writeOutVarVal(pDnp30->soe_sync_err);
    //     return -1;
    // }
    // pDnp30->soe_sync_err = 0;
    // TRACE_NET("soe_sync_err[%u]", pDnp30->soe_sync_err);
    // writeOutVarVal(pDnp30->soe_sync_err);

    soe_sync_prot_t *soe = (soe_sync_prot_t *)txbuf;
    soe_sync_item   *p_item;
    int i;
    char *p_offset = NULL;
    TRACE_NET("sync soe >> TI[%u] name[%s] index[%u], sec[%u] usec[%u] soe_val[%u]",    ti,
                                                                                        item.soe_name,
                                                                                        item.soe_index,
                                                                                        item.soe_sec,
                                                                                        item.soe_usec,
                                                                                        item.soe_val);

    soe->head = SOE_SYNC_PROT_HEAD;
    soe->TI = ti;
    soe->type = soe_type;
    soe->channle = channle;
    soe->num = num;
    p_item = (soe_sync_item *)soe->item;
    p_offset = soe->item;
    for ( i = 0; i < soe->num; i++)
    {
        /* code */
        memcpy(p_item, &item, sizeof(soe_sync_item));
        p_item++;
        p_offset += sizeof(soe_sync_item);
    }
    Uint16 total_Len = (p_offset - txbuf);
    TRACE_NET("len [%u]", total_Len);
    total_Len += 1;
    soe->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    print_hex(txbuf, total_Len);
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));       //发送到备机
    return 0;
}

int sync_time_to_standby(long long dnp_time)
{
    TRACE_NET("CALL sync_time_to_standby");

    char txbuf[128] = {0};
    soe_sync_prot_t *sync_time = (soe_sync_prot_t *)txbuf;
    char *p_item = NULL;

    sync_time->head = SOE_SYNC_PROT_HEAD;
    sync_time->TI = TI_SYNC_TIME;
    sync_time->type = 0xff;
    sync_time->num = 1;
    p_item = sync_time->item;
    memcpy(p_item, &dnp_time, sizeof(dnp_time));
    p_item += sizeof(dnp_time);

    Uint16 total_Len = (p_item - txbuf);
    total_Len += 1;
    TRACE_NET("len [%u]", total_Len);

    sync_time->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    //print_hex(txbuf, total_Len);
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));       //同步时间到备机
    return 0;
}

int sync_fini_ack(Uint16 dnp)
{
    printf("CALL sync_fini_ack \n");

    char txbuf[128] = {0};
    soe_sync_prot_t *sync_ack = (soe_sync_prot_t *)txbuf;
    char *p_item = NULL;

    sync_ack->head = SOE_SYNC_PROT_HEAD;
    sync_ack->TI = TI_SYNC_ACK;
    sync_ack->type = 0xff;
    sync_ack->channle = dnp;
    sync_ack->num = 1;
    // sync_ack->item[0] = dnp & 0x0ff;    //dnp通道号
    Uint16 total_Len = 7;
    printf("len [%u]", total_Len);
    sync_ack->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    print_hex(txbuf, total_Len);
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));      
    return 0;
}

// int sync_break_info_to_standby(break_info_t me)
// {
//     TRACE_NET("CALL sync_break_info_to_standby");

//     char txbuf[128] = {0};
//     soe_sync_prot_t *sync_break = (soe_sync_prot_t *)txbuf;
//     char *p_item = NULL;

//     sync_break->head = SOE_SYNC_PROT_HEAD;
//     sync_break->TI = TI_SYNC_BREAK_INFO;
//     sync_break->type = 0xff;
//     sync_break->num = 1;
//     p_item = sync_break->item;
//     memcpy(p_item, &me, sizeof(break_info_t));
//     p_item += sizeof(break_info_t);

//     Uint16 total_Len = (p_item - txbuf);
//     TRACE_NET("len [%u]", total_Len);

//     sync_break->len = total_Len -2;    //数据长度，不包括头字段、长度字段
//     print_hex(txbuf, total_Len);
//     sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));       //同步时间到备机
//     return 0;
// }


// static int sync_soe_confirm(int sock_fd)
// {    
//     char txbuf[128] = {0};

//     soe_sync_prot_t *soe = (soe_sync_prot_t *)txbuf;
//     soe_sync_item   *p_item;
//     int i;
    
//     soe->head = SOE_SYNC_PROT_HEAD;
//     soe->TI = TI_ACK;
//     soe->type = 0;
//     soe->num = 0;
//     p_item = (soe_sync_item *)soe->item;
//     soe->len = 3;    //数据长度，不包括头字段、长度字段
//     //print_hex(txbuf, 5);
//     TRACE_NET("SOE Confirm");
//     sendto(sock_fd, txbuf, 5, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
//     return 0;
// }

#endif

void print_hex(const char *buffer, const Uint16 len)
{
    if((buffer == NULL) || (len == 0)) return;

#if  (ENABLE_DEBUG == 1)
    int i;
    for ( i = 0; i < len; i++)
    {
        if((i % 16) == 0) printf("\t\n");
        printf("%02x ", buffer[i]);
        if(((i+1) % 4) == 0) printf(" ");
    }
    printf("\t\n");
#endif    
}
