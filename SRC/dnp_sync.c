/*
 * @Author: clay
 * @Date: 2025-04-01 14:53:33
 * @LastEditors: clay
 * @LastEditTime: 2025-09-05 14:29:58
 * @FilePath: \3.ProjectSource\rtpd.hmi\hmi2.1\dnp30\SRC\dnp_sync.c
 * @Description: 
 * 
 * Copyright (c) 2025 by ${git_name_email}, All Rights Reserved. 
 */
#include <pthread.h>
#include "dnp_sync.h"
#include "adlist.h"
#include "Dnp30Map.h"
#include "Dnp30Process.h"
#include "Dnp30.h"
#include "AppDnp.h"

int serv_sock; 
struct sockaddr_in serv_addr;
char message[BUF_SIZE];
int sock_cli;
struct sockaddr_in serv_addr;
pthread_mutex_t lock;

// static Uint32   soe_sync_frame_ack_cnt = 0;     /**< SOE同步帧确认计数 */
// static Uint32   soe_sync_frame_cnt = 0;         /**< SOE同步帧发送计数 */

// SOE_Vector_t suspend_SOE_Vector;
// SOE_Vector_t confirm_SOE_Vector;

static void udp_server_task(void *ctx)
{
    (void)ctx;
    
    struct sockaddr_in cli_addr;
    socklen_t cli_len = sizeof(cli_addr);
    int i;
    DNP *dnp = NULL;
    soe_sync_prot_t *soe;
    char *p;
    int remainer_len; 
    fd_set  readFds;
    // list    *plist = NULL;
    SOE_Vector_t *pvec = NULL;
    struct timeval tv = {
        .tv_sec = 0,
        .tv_usec = 100000
    };

    while(1) 
    {  
        // FD_ZERO(&readFds);
        // FD_SET(serv_sock,&readFds);
        // int ret = select(serv_sock+1,&readFds,NULL,NULL,&tv);

        // if((ret > 0) && (FD_ISSET(serv_sock,&readFds)))
        // { 
            int n = recvfrom(serv_sock, message, BUF_SIZE, 0, (struct sockaddr*)&cli_addr, &cli_len);
            if ((n == 0) || (message[0] != SOE_SYNC_PROT_HEAD))
            {
                continue;
            }
            // printf("client info [ip: %s] \n", inet_ntoa(cli_addr.sin_addr));
            // flag = 1;
            // if(*pDnp30->dev_mode == 1) 
            // {
            //     printf("master >> ");
            // }
            // else
            // {
            //     printf("slave >> ");
            // }
            // printf("recv byte [%u] \n", n);
            // print_hex(message, n);
            
            // while (((*p) != SOE_SYNC_PROT_HEAD) && (p != NULL) && (n > 0)) //找报文头
            // {
            //     /* code */
            //     p++;
            //     n--;
            // }
            pthread_mutex_lock(&lock);
            p = message;
            remainer_len = n;
            char *pitem;
            while (remainer_len > 0)
            {  
                soe = (soe_sync_prot_t *)p;
                TRACE_NET("F: %s L: %u >> TI[%u] \n", __FILE__, __LINE__, soe->TI);
                switch (soe->TI)
                {
                case TI_SOE_SUSPEND: 
                {
                    if (soe->channle < MAXCONSOLE)
                    {
                        dnp = &app_dnp[soe->channle];
                        pvec = &dnp->suspend_SOE_Vector;
                    }
                    break;
                }
                case TI_SOE_COMFIRM: 
                {
                    if (soe->channle < MAXCONSOLE)
                    {
                        dnp = &app_dnp[soe->channle];
                        pvec = &dnp->confirm_SOE_Vector;
                    }
                    break;
                }
                case TI_SYNC_TIME: 
                {
                    long long dnp_time;
                    memcpy(&dnp_time, soe->item, sizeof(dnp_time));
                    struct timeval write_timeval;
                    write_timeval.tv_sec = dnp_time/1000000;
                    write_timeval.tv_usec = (dnp_time%1000000);
                    // printf("sec[%u] usec[%u]", write_timeval.tv_sec, write_timeval.tv_usec);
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
                    break;
                }
                case TI_SYNC_ACK:
                {
                    // Uint16 dnp_idx = soe->item[0] & 0xff;
                    Uint16 dnp_idx = soe->channle & 0xff;
                    TRACE_NET("dnp_idx[%u] \n", dnp_idx);
                    if(dnp_idx < MAXCONSOLE)
                    {
                        DNP *dnp = &app_dnp[dnp_idx];
                        if (dnp != NULL)
                        {
                            dnp->last_dnp_trip_addr = pDnp30->p_sram_trip_file->header.rpt_addr;
                            dnp->last_dnp_selfsuperv_addr = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
                            dnp->last_dnp_binchg_addr = pDnp30->p_sram_binchg_file->header.rpt_addr;
                            TRACE_NET("Synchronize the SOE to the latest \n");
                        }
                    }
                    break;
                }
                default:
                    TRACE_NET("TI is error");
                    break;
                }

                if ((soe->TI == TI_SOE_SUSPEND) || (soe->TI == TI_SOE_COMFIRM))
                { 
                    #if (ENABLE_DEBUG == 1)
                    // printf("SOE >> type[%u] num[%u] \n", soe->type, soe->num);
                    #endif
                    pitem = soe->item;
                    for ( i = 0; i < soe->num; i++)
                    {
                        soe_sync_item item;
                        memcpy(&item, pitem, sizeof(soe_sync_item));
                        TRACE_NET("sync soe >> name[%s] index[%u], sec[%u] usec[%u] soe_val[%u] \n",item.soe_name,
                                                                                                    item.soe_index,
                                                                                                    item.soe_sec,
                                                                                                    item.soe_usec,
                                                                                                    item.soe_val);
                        pitem += sizeof(soe_sync_item);
                        // if(pvec->soe_cnt >= SOE_MAX_NUM)
                        // {
                        //     DNP_clearSOEVector(dnp);
                        // }
                        DNP_appendSOE(pvec, item);  
                    }
                }
                remainer_len -= soe->len + 3;
                p += soe->len + 3;
                // for ( i = 0; i < soe->num; i++)
                // {
                //     soe_sync_item *item = (soe_sync_item *)calloc(1, sizeof(soe_sync_item));
                //     memcpy(item, pitem, sizeof(soe_sync_item));
                //     #if (ENABLE_DEBUG == 1)
                //     printf("sync soe >> name[%s] index[%u], sec[%u] usec[%u] soe_val[%u] \n", item->soe_name,
                //                                                                                 item->soe_index,
                //                                                                                 item->soe_sec,
                //                                                                                 item->soe_usec,
                //                                                                                 item->soe_val);
                //     #endif
    
                //     pitem += sizeof(soe_sync_item);
                //     if(plist->len >= 4096)
                //     {
                //         listEmpty(plist);
                //     }
                //     listAddNodeTail(plist, item);
                //     printf("SOE number [%u]", plist->len);
                // } 
            }
            pthread_mutex_unlock(&lock);
        // }
        // else if (ret == 0)
        // {
        //     // printf("fd timeout !!! \n");
        // }
        // else
        // {
        //     printf("fd error [%d] \n", errno);
        // } 
    }
    close(serv_sock);
    printf("udp_server_task exit");
}


int create_udp_server(void *dnp30, const Uint16 port)
{
    // 创建UDP socket
    DNP30 *dp = (DNP30 *)dnp30;

    serv_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if(serv_sock < 0)
    {
        printf("create udp server fail");
        return -1;
    }

    pthread_mutex_init(&lock, NULL);

    // 清零地址结构体
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET; // IPv4
    serv_addr.sin_addr.s_addr = INADDR_ANY; // 任意地址
    serv_addr.sin_port = htons(port); // 端口号

    // 绑定socket到地址
    bind(serv_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
    newThread(0, 30, udp_server_task, dp);
    return 0;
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

int sync_soe_to_standby(Uint8 ti, Uint8 soe_type, Uint8 channle, Uint8 num, const soe_sync_item item)
{
    char txbuf[128] = {0};
    soe_sync_prot_t *soe = (soe_sync_prot_t *)txbuf;
    soe_sync_item   *p_item;
    int i;
    char *p_offset = NULL;
    DNP_DEBUG("sync soe >> TI[%u] name[%s] index[%u], sec[%u] usec[%u] soe_val[%u]",ti,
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
    for ( i = 0; i < num; i++)
    {
        /* code */
        memcpy(p_item, &item, sizeof(soe_sync_item));
        p_item++;
        p_offset += sizeof(soe_sync_item);
    }
    Uint16 total_Len = (p_offset - txbuf);
    // printf("len [%u]", total_Len);
    total_Len += 1;
    soe->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));       //发送到备机
    return 0;
}

int sync_time_to_standby(long long dnp_time)
{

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
    // printf("len [%u]", total_Len);

    sync_time->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    //print_hex(txbuf, total_Len);
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));       //同步时间到备机
    return 0;
}

int DNP_appendSOE(SOE_Vector_t *pvec, soe_sync_item soe)
{
    if(pvec->soe_cnt >= SOE_MAX_NUM)
    {
        // printf("SOE Vector Full \n");
        // return -1;
        pvec->soe_cnt = 0;      //如果数量超过阈值，则从头开始存放
    }
    memcpy(&pvec->soe[pvec->soe_cnt++], &soe, sizeof(soe_sync_item));
    return 0;
}

void DNP_clearSOEVector(void *dnp)
{
    DNP *dp = (DNP *)dnp;

    if(dp->suspend_SOE_Vector.soe_cnt == 0) return;
    Uint16 i;
    for ( i = 0; i < dp->suspend_SOE_Vector.soe_cnt; i++)
    {
        /* code */
        memset(&dp->suspend_SOE_Vector.soe[i], 0, sizeof(soe_sync_item));
    }
    dp->suspend_SOE_Vector.soe_cnt = 0;

    if(dp->confirm_SOE_Vector.soe_cnt == 0) return;
    for ( i = 0; i < dp->confirm_SOE_Vector.soe_cnt; i++)
    {
        /* code */
        memset(&dp->confirm_SOE_Vector.soe[i], 0, sizeof(soe_sync_item));
    }
    dp->confirm_SOE_Vector.soe_cnt = 0;
}

int sync_fini_ack(Uint16 dnp)
{
    TRACE_NET("CALL sync_fini_ack \n");

    char txbuf[128] = {0};
    soe_sync_prot_t *sync_ack = (soe_sync_prot_t *)txbuf;

    sync_ack->head = SOE_SYNC_PROT_HEAD;
    sync_ack->TI = TI_SYNC_ACK;
    sync_ack->type = 0xff;
    sync_ack->channle = dnp;
    sync_ack->num = 1;
    // sync_ack->item[0] = dnp & 0x0ff;    //dnp通道号
    Uint16 total_Len = 7;
    // printf("len [%u]", total_Len);
    sync_ack->len = total_Len -2;    //数据长度，不包括头字段、长度字段
    sendto(sock_cli, txbuf, total_Len, 0, (struct sockaddr*)&serv_addr, sizeof(serv_addr));      
    return 0;
}


int DNP_compareSOE(SOE_Vector_t *vec, UNS_ITEM const lv_uns_item)
{
    int flag = 0;
    size_t i;
    soe_sync_item *p_sync_soe_item;

    if(vec->soe_cnt == 0) return flag;
    for ( i = 0; i < vec->soe_cnt; i++)       //遍历SOE
    {
        p_sync_soe_item = &vec->soe[i];
        TRACE_NET("check list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
                                                                                p_sync_soe_item->soe_index,
                                                                                p_sync_soe_item->soe_name,
                                                                                p_sync_soe_item->soe_val,
                                                                                p_sync_soe_item->soe_sec,
                                                                                p_sync_soe_item->soe_usec);
    
        if((p_sync_soe_item->soe_index == lv_uns_item.index)          && 
        (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)    &&
        (p_sync_soe_item->soe_val == lv_uns_item.value)               &&
        (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec) &&
        (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
        {  
            //判断SOE名称和索引是否一致
            TRACE_NET("SOE is in the list");
            flag = 1;
            break;
        }
    }
#if 0
    TRACE_NET("suspend SOE num [%u]", vec->soe_cnt);
    if((vec->soe_cnt > 0) && (vecType == SUSPEND_SOE))
    {
        //如果同步soe列表不为空，则说明发生过主备切换
        pthread_mutex_lock(&lock);
        TRACE_NET("An active/standby switchover occurs. Procedure");
        // listNode *suspend_soe_node;
        // listNode *confirm_soe_node;
        
        // listIter *iter = listGetIterator(dnp->suspend_sync_soe_list, AL_START_TAIL);
        // while ((suspend_soe_node = listNext(iter)))
        // {
        //     p_sync_soe_item = (soe_sync_item *)suspend_soe_node->value;
        //     TRACE_NET("check suspend list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
        //                                                                             p_sync_soe_item->soe_index,
        //                                                                             p_sync_soe_item->soe_name,
        //                                                                             p_sync_soe_item->soe_val,
        //                                                                             p_sync_soe_item->soe_sec,
        //                                                                             p_sync_soe_item->soe_usec);
        
        //     if((p_sync_soe_item->soe_index == lv_uns_item.index)          && 
        //     (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)    &&
        //     (p_sync_soe_item->soe_val == lv_uns_item.value)               &&
        //     (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec) &&
        //     (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
        //     {  
        //         //判断SOE名称和索引是否一致
        //         TRACE_NET("SOE is in the suspended list");
        //         flag = 1;
        //         free(iter);
        //         break;
        //     }
        // }
        for ( i = 0; i < vec->soe_cnt; i++)       //遍历挂起的SOE
        {
            /* code */
            p_sync_soe_item = &vec->soe[i];
            TRACE_NET("check suspend list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
                                                                                    p_sync_soe_item->soe_index,
                                                                                    p_sync_soe_item->soe_name,
                                                                                    p_sync_soe_item->soe_val,
                                                                                    p_sync_soe_item->soe_sec,
                                                                                    p_sync_soe_item->soe_usec);
        
            if((p_sync_soe_item->soe_index == lv_uns_item.index)          && 
            (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)    &&
            (p_sync_soe_item->soe_val == lv_uns_item.value)               &&
            (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec) &&
            (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
            {  
                //判断SOE名称和索引是否一致
                TRACE_NET("SOE is in the suspended list");
                flag = 1;
                break;
            }
        }
        
        if(flag != 1)
        {
            TRACE_NET("SOE is not in the suspent list");
        }
        pthread_mutex_unlock(&lock);
    }
    else
    {
        TRACE_NET("confirm SOE num [%u]", vec->soe_cnt);
        if(vec->soe_cnt > 0)
        {
            pthread_mutex_lock(&lock);

            for ( i = 0; i < vec->soe_cnt; i++)
            {
                /* code */
                p_sync_soe_item = &vec->soe[i];
                TRACE_NET("check confirm list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
                                                                    p_sync_soe_item->soe_index,
                                                                    p_sync_soe_item->soe_name,
                                                                    p_sync_soe_item->soe_val,
                                                                    p_sync_soe_item->soe_sec,
                                                                    p_sync_soe_item->soe_usec);

                if((p_sync_soe_item->soe_index == lv_uns_item.index)         && 
                (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)   &&
                (p_sync_soe_item->soe_val == lv_uns_item.value)              &&
                (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec)&&
                (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
                {
                    //判断SOE名称和索引是否一致
                    TRACE_NET("SOE is in the confirmation list");
                    flag = 1;
                    break;
                }
            }
            
            // iter = listGetIterator(dnp->confirm_sync_soe_list, AL_START_TAIL);
            // while ((confirm_soe_node = listNext(iter)))
            // {
            //     p_sync_soe_item = (soe_sync_item *)confirm_soe_node->value;
            //     TRACE_NET("check confirm list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
            //                                                         p_sync_soe_item->soe_index,
            //                                                         p_sync_soe_item->soe_name,
            //                                                         p_sync_soe_item->soe_val,
            //                                                         p_sync_soe_item->soe_sec,
            //                                                         p_sync_soe_item->soe_usec);

            //     if((p_sync_soe_item->soe_index == lv_uns_item.index)         && 
            //     (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)   &&
            //     (p_sync_soe_item->soe_val == lv_uns_item.value)              &&
            //     (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec)&&
            //     (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
            //     {
            //         //判断SOE名称和索引是否一致
            //         TRACE_NET("SOE is in the confirmation list");
            //         flag = 2;
            //         free(iter);
            //         break;
            //     }
            // }
            pthread_mutex_unlock(&lock);
        }
        else
        {
            TRACE_NET("SOE is not in the confirmation list");
        }
    }
#endif
    return flag;
}

























