/*
 * @Author: clay
 * @Date: 2024-07-17 09:18:35
 * @LastEditors: clay
 * @LastEditTime: 2025-02-07 14:36:23
 * @FilePath: \ProjectSource\rtpd.hmi\hmi2.1\dnp30\INC\Dnp30Process.h
 * @Description: 
 * 
 * Copyright (c) 2024 by ${git_name_email}, All Rights Reserved. 
 */
#ifndef _DNP_PROCESS_H
#define _DNP_PROCESS_H

#include <sys/time.h>
#include "uapcslave.h"

// 应用层状态机
enum APP_STATE
{
    APP_STATE_INIT_UNS,             //初始化状态
    APP_STATE_IDLE,                 //空闲状态
    APP_STATE_SOL_CON,              //请求确认状态
    APP_STATE_UNSOL_CON             //非请确认状态
};

typedef struct 
{
    char name[NAME_STRING_LEN];
    Uint32 index;                 // ��SOE��Ӧ��������
    Uint8 type;                   // 非请响应类型
    Uint8 class;                  // 类
    Uint8 unso;                   // 非请响应
    struct timeval new_time_val;  // ��λʱ��
    Uint8 value;                  // value  ����λΪdco
    //clay
    Uint16  addr;
    Uint16  kind;                 
} UNS_ITEM;


/**
 * @brief   同步soe节点
 */
typedef struct sync_soe_node
{
    Uint32 act_index;               
    Uint16 rtp_pos;
    Uint8  refer_tab_index;
}sync_soe_node_t;


enum UNS_TYPE {UNS_NULL_TYPE, UNS_SOE_TYPE, UNS_AI_TYPE};


#endif
