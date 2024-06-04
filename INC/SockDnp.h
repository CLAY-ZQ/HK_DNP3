/*
 * @Author: clay
 * @Date: 2024-03-20 16:34:46
 * @LastEditors: clay
 * @LastEditTime: 2025-09-08 10:46:39
 * @FilePath: \3.ProjectSource\rtpd.hmi\hmi2.1\dnp30\INC\SockDnp.h
 * @Description: 
 * 
 * Copyright (c) 2024 by ${git_name_email}, All Rights Reserved. 
 */
/***************************************************************************
                          rtx.h  -  description
                             -------------------
    begin                : Thu Nov 15 2001
    copyright            : (C) 2001 by liy
    email                : leehappy00@mails.tsinghua.edu.cn
 ***************************************************************************/
#ifndef _sockDnp_h
#define _sockDnp_h

#include <sys/socket.h>
#include <errno.h>
#include <fcntl.h>
#include <arpa/inet.h>

#include "fd.h"
#include "Dnp30.h"
#include "fd103.h"


#define SOCK_BUFFER_MAX_LENGTH     8192
#define MAX_TCP_RESEND_TIMES  5				// TCP�����ط�����

struct DNP_TCPMSG                
{
    //unsigned char head[2];                        // 0x6405H
    //unsigned char link_control;
    //unsigned char dest_addr_l;
    //unsigned char dest_addr_h;
    //unsigned char src_addr_l;
    //unsigned char src_addr_h;
    //unsigned char th;
    
    unsigned char data[3000];
} __attribute__((packed));


struct CONSOLE
{
    DNP*    dnp;
    int     fd;
    int     socket_pipe[2];
    int     rd_cursor;
    char    buf[MAX_FD103_BUF_LEN];  
    Uint16  addr;                         
    Uint16  tcp_timeout;                  
    Uint16  respond_timeout;              
    Uint32 remote_addr;
};

// ����9785C��ʱ�����ǲ�����TCP���ӵģ�Ϊ�˴���˫������¶�ʱֻ����һ�������Ӷ�UDP���ݱ�ŵĴ���
typedef struct 
{
    Uint32  clientip;
    Uint16  addr;
    Uint16  msg_num;                      // ���ݱ��
    Uint16  udp_timeout;                  // udp�˿ڳ�ʱû�н��յ����ݵ�ʱ�������
    char    used;
} UDP_CONSOLE;

extern struct  CONSOLE tcp_console[];

extern void dnpCloseAllConn(void);
extern void dnpRestartSocket(void);
extern void dnpCheckSockActivity(struct CONSOLE *dp);
extern int dnpTcpReadMessage(struct CONSOLE *dp);
extern void dnpCheckMsgToSend(void);
void dnpCloseTcpConsole(struct CONSOLE *dp);
void dnpCloseTcpListen(void);

extern int  dnpHasAsdu1(DNP *app103);
extern int  dnpHasAsdu2(DNP *app103);
extern int  dnpGetAsdu1(DNP *app103, char *asdu);
extern int  dnpGetAsdu2(DNP *app103, char *asdu);

extern int dnpAddL1ListBufWithCheck(DNP *dp, char* buf, int size);
extern int dnpAddL2ListBufWithCheck(DNP *dp, char* buf, int size);

//====================================================================
//�ⲿ�ӿں���
//====================================================================
extern void newNetDnp(DNP30 *dp);
extern int initNetDnp(void);
extern void *DNP_net_task(void* arg);



//Network card management  External API
extern int net_eth_state(char *eth_name, char *state);
extern int net_eth_state_is_up(char *eth_name);
extern int net_eth_get_mac(char *eth_name, unsigned char *mac);
extern int net_eth_set_mac(char *eth_name, unsigned char *mac);
extern int net_eth_get_ipv4_addr(char *eth_name, unsigned char *ip, unsigned char *netmask);
extern int net_eth_set_ipv4_addr(char *eth_name, unsigned char *ip, unsigned char *netmask);
extern int net_route_add_default_gateway(unsigned char *gw);
extern int net_route_get_default_gateway(char *eth_name, unsigned char *gw);


#define ENABLE_SOE_SYNC               ( 0 )

#if (ENABLE_SOE_SYNC == 1)
#define SOE_SYNC                       1
#define BUF_SIZE                       1024
#define SOE_SYNC_SERVER_PORT           1250
#define SOE_SYNC_PROT_HEAD             0xaa

#define TI_SOE_SUSPEND                 0           
#define TI_SOE_COMFIRM                 1
#define TI_ACK                         2        /**< 服务端确认帧 */
#define TI_SYNC_TIME                   3
#define TI_SYNC_BREAK_INFO             4
#define TI_SYNC_ACK                    5

#define SOE_TYPE_SELFSUPERV            0
#define SOE_TYPE_BINCHG                1
#define SOE_TYPE_TRIP                  2

/**
 * @brief   用于主备SOE同步协议
 */
#pragma pack(1)
typedef struct soe_sync_prot 
{
    Uint8   head;                       /**< 帧头(1个字节) */
    Uint8   len;                        /**< 数据长度 */
    Uint8   TI;                         /**< 类型标识符( 0: suspend  1: confirm 2: ack) */
    Uint8   type;                       /**< soe类型 (0: 自检引用表  1: 变位引用表  2: 动作引用表) */
    Uint8   channle;                    /**< dnp通道号,对应每个主站 */
    Uint8   num;                        /**< 数量 */
    char    item[1];            
}soe_sync_prot_t;


typedef struct 
{
    /* data */
    char    soe_name[NAME_STRING_LEN];  /**< soe名称 */
    Uint16  soe_index;                  /**< soe序号 */
    long    soe_sec;                    /**< soe时间秒值 */
    long    soe_usec;                   /**< soe时间微秒值 */
    Uint16  soe_val;                    /**< soe值 */
    Uint8   soe_kind;                   /**< 挂起/确认 */

}soe_sync_item;
/* 断点信息 */
typedef struct break_info {
    Uint16  dnp_index;          //通道索引
    Uint16  selfsuperv_addr;    //自检表地址
    Uint16  binchg_addr;        //变位表地址
    Uint16  trip_addr;          //跳闸表地址
}break_info_t;

#pragma pack()




/**
 * @brief   创建一个UDP服务器
 * @param   端口
 * @return  成功返回0，失败返回-1
 */
int create_udp_server(DNP30 *dnp30, Uint16 port);

/**
 * @brief   创建一个客户端
 * @param   服务器IP地址
 * @param   服务器端口
 */
int create_udp_client(const char *srv_addr, const Uint16 port);

/**
 * @brief   关闭udp
 */
int udp_close(const int socket);

/**
 * @brief   增加同步SOE到就绪链表中
 */
void add_to_ready_list(soe_sync_item item);

int sync_soe_to_standby(Uint8 ti, Uint8 soe_type, Uint8 channle, Uint8 num, const soe_sync_item item);
/**
 * @brief   同步主机时间到备机
 */
int sync_time_to_standby(long long dnp_time);

/* 同步完成确认，备机发送到主机*/
int sync_fini_ack(Uint16 dnp);

/**
 * @brief   同步断点信息到备机
 */
int sync_break_info_to_standby(break_info_t me);


void print_hex(const char *buffer, const Uint16 len);


/**
* @brief checks whether the ontology is the latest DNP connection
* @param active DNP connection
* @param timestamp
* @return returns 0 if yes, not -1
*/
int isLastDNPConnection(list *dnp_list, const time_t timestamp);

#endif

#endif


