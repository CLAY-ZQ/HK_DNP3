/*
 * @Author: clay
 * @Date: 2024-03-20 16:34:46
 * @LastEditors: clay
 * @LastEditTime: 2024-03-27 16:17:26
 * @FilePath: \DNP30\rtpd.hmi\hmi2.1\dnp30\INC\Dnp30Map.h
 * @Description: 
 * 
 * Copyright (c) 2024 by ${git_name_email}, All Rights Reserved. 
 */
#ifndef _DNP30_MAP_H
#define _DNP30_MAP_H

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "listbuf.h"
#include "Dnp30.h"
#include "AppDnp.h"
#include "uart.h"

#define DNP_MAP_NUM 4


#define GRP_TYPE_UNDEF                      0               // 未定义
#define GRP_TYPE_TRIP                       1               // 动作元件
#define GRP_TYPE_SELFSUPERV                 2               // 装置自检
#define GRP_TYPE_BINARY                     3               // 遥信
#define GRP_TYPE_ENABLE_BI                  4               // 硬压板
#define GRP_TYPE_TELEMETER                  5               // 遥测
#define GRP_TYPE_TELECTRL                   6               // 遥控
#define GRP_TYPE_TELEREGULATE               7               // 遥调
#define GRP_TYPE_TELEPLUSE                  8               // 遥脉
#define GRP_TYPE_ENABLE_VBI                 9               // 软压板
#define GRP_TYPE_MEASURE                    10              // 测量
#define GRP_TYPE_PARAMETER                  11              // 参数
#define GRP_TYPE_SETTING                    12              // 定值
#define GRP_TYPE_FAULTINFO                  13              // 故障信息
#define GRP_TYPE_EXTEND                     17              // 扩展输出
#define GRP_TYPE_FORWARD                    18              //转发
// #define GRP_TYPE_SETTINGNO            20              // 定值区号
//#define GRP_TYPE_EQUIP_DESC                 15              // 装置描述

extern char *getTypeStr(int type);


typedef struct 
{
    Uint8 type;                    //数据点类型
    char sAddr[NAME_STRING_LEN];   //短地址
    float deadband;                //死区
    int factor;                    //系数
    Uint16 item_index;             //索引
    Uint8 valid;                    // 信号是否有效（隐含）	
	Uint8 class;                    // 信号的class
    Uint8 unso;                     // 信号的unsolicited    
    Uint16 point;                   //点号
    Uint8  dstpid;                  //目标pid,港灯RTU用于对下遥控/遥调转发
    int    lv_analog_int_last;      //上一次模拟量值[-32768-32767]
    DESCRIPTION *p_signal_desc;     // 信号的描述指针
    SIGNAL_VALUE *p_signal_value;   // 信号的取值指针
    LOGIC2COMM *p_logic2comm;       // 遥控遥调
    SETTING setting_info;           // 定值的组号条目号
} ITEM_INFO;

typedef struct
{
    Uint16 num;   
    char key_str[NAME_STRING_LEN];
    ITEM_INFO *item;   
} DNP_ITEM;

typedef struct
{
    int exist;                              //文件是否存在
    char file_name[NAME_STRING_LEN];        //文件名
    DNP_ITEM bi_item;
    DNP_ITEM bo_item;
    DNP_ITEM ai_item;
    DNP_ITEM ao_item;
    DNP_ITEM po_item;
        
    Uint16 *p_trip_item_index;                  /**< 动作引用表条目 */
    Uint16 *p_selfsuperv_item_index;            /**< 自检引用表条目 */
    Uint16 *p_binchg_item_index;                /**< 变位引用表条目 */
    Uint16 *p_telemeter_item_index; 
    Uint16 *p_analog_item_index; 
    Uint16 *p_fault_info_item_index; 
    Uint16 *p_telectrl_item_index;   
    Uint16 *p_teleregulate_item_index;  
    Uint16 *p_telepluse_item_index;     //新增遥脉
} DNP_MAP;

extern DNP_MAP dnp_map[];

extern int initDnpMap(DNP30 *dp);
extern int getAiAoValue(DNP *dnp, ITEM_INFO *p_item_info, float *p_analog_value);

#endif
