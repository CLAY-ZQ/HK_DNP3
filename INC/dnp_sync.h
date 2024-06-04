#ifndef _DNP_SYNC_H
#define _DNP_SYNC_H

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
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <errno.h>
#include <fcntl.h>
#include <arpa/inet.h>


#include "enums.h"
#include "Dnp30Process.h"

#define SOE_SYNC                       1
#define BUF_SIZE                       1024
#define SOE_SYNC_SERVER_PORT           1250
#define SOE_SYNC_PROT_HEAD             0xaa
#define SOE_MAX_NUM                    1024

#define SUSPEND_SOE                    (1)
#define CONFIRM_SOE                    (2)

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
    char    soe_name[50];              /**< soe名称 */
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

typedef struct SOE_Vector {
    soe_sync_item soe[SOE_MAX_NUM];        //存放SOE记录
    Uint16  soe_cnt;                //存放的SOE数量
}SOE_Vector_t;


/**
 * @brief 创建UDP客户端
 */
int create_udp_client(const char *srv_addr, const Uint16 port);

/**
 * @brief   创建一个UDP服务器
 * @param   端口
 * @return  成功返回0，失败返回-1
 */
int create_udp_server(void *dnp30, Uint16 port);

/**
 * @brief   关闭udp
 */
int udp_close(const int socket);

/**
 * @brief   主机同步SOE到备机
 * @param   类型标识符
 * @param   SOE类型
 * @param   通道号
 * @param   SOE数量
 * @param   SOE数据
 */
int sync_soe_to_standby(Uint8 ti, Uint8 soe_type, Uint8 channle, Uint8 num, const soe_sync_item item);
/**
 * @brief   同步主机时间到备机
 */
int sync_time_to_standby(long long dnp_time);

/**
 * @brief   追加一个SOE
 */
int DNP_appendSOE(SOE_Vector_t *pvec, soe_sync_item soe);

/**
 * @brief   清空SOE容器
 */
void DNP_clearSOEVector(void *dnp);

/**
 * @brief  比较新的SOE是否在挂起列表中
 */
int DNP_compareSOE(SOE_Vector_t *vec, UNS_ITEM const lv_uns_item);

/* 同步完成确认，备机发送到主机*/
int sync_fini_ack(Uint16 dnp);


















#endif
