
/**********************************************************************
* FileName:                    Dnp30.c
*
* Hardware:                    NR1101
*                              
* Description:                 DNP通讯元件(包含串口和以太网)
*                              
* Author:                      LiDewen, Nari-Relays
*                              
* History:                     Created at 2011.06.13
*                              
* Version:                     1.0
*
* Rev History:  
*       <Author>        <Data>        <Version>        <Description>
*       LiDewen        2011/06/13       1.00             Created
**********************************************************************/

#include <unistd.h>
#include <math.h>

#include "HMISub.h"
#include "SRAMManager.h"
#include "AppDnp.h"
#include "Dnp30.h"
#include "uart.h"
#include "SockDnp.h"
#include "Dnp30Map.h"
#include "Dnp30Process.h"

#include "netManager.h"
#include "sys_monitor.h"
#include "dnp_sync.h"
#include "log.h"
#include "dnputil.h"

Uint16 *sram_dnp_trip_addr;
Uint16 *sram_dnp_selfsuperv_addr;
Uint16 *sram_dnp_binchg_addr;

#include "Dnp30Init.c"

//--------------------------------------------------------------------------------
//   Function: newDnp30
//      Input: 
//     Output: 
//     Return: void
//Description: Dnp30元件构造函数，被其他的控制任务调用
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//    LiDewen       2011-06-13 13:45          Created
//--------------------------------------------------------------------------------
DNP30 *newDnp30(Component *Parent,const char *Name)
{
    // 创建一个新的DNP30对象
    DNP30 *dp;
    char *p_args;
    char str[64];
    int i = 0;    
	char dnp_ver[] = "1.00";
        
    dp=(DNP30 *)calloc(1,sizeof(DNP30));
    if (!dp) 
    {
        DNP_DEBUG("calloc new Dnp failed!\n");
        return NULL;
    }

    dp->type_name = "Dnp30";
    dp->name = Name;
    dp->parent = Parent;
    dp->InitComponent = initDnp30;
    
    //register component self        
    defineComponent((Component*)dp);

    p_args = getConfigArgs();
    if(p_args==NULL)
    {
        perror("ERROR : DNP30 Component getConfigArgs() failed!\n");
        return NULL;
    }
    strcpy(dp->component_args,p_args);
    char **fields;
    int fields_num = parse_colon_separated_string(dp->component_args, &fields);
    for ( i = 0; i < fields_num; i++)
    {
        /* code */
        printf("fields = %s \n", *fields);
    }
    
    // input
    linkSignalInWithPtr((Component*)dp,(void**)&(dp->p_extern_set_time_enable),"B??.SyncTime.extern_set_time_enable");

    // 简化PPC进程间连线,如果信号不存在或重复连接不影响初始化
    linkSignalInWithPtr((Component*)dp,(void**)&(dp->p_comm_test_enable),"B??.Lcd.comm_test_enter");
    linkSignalInWithPtr((Component*)dp,(void**)&(dp->p_event_rpt_cleared),"B??.Event.event_rpt_cleared");
    linkSignalInWithPtr((Component*)dp,(void**)&(dp->p_event_wave_syn),"B??.sram_file_clear");
	
    defineSignalIn((Component*)dp,(void**)&(dp->p_remote_control_input),"remote_control_input type=b level=2"); // 控制软压板、切区、定值；也可拉线控制YKYT
    defineSignalIn((Component*)dp,(void**)&(dp->p_dsp_ykyt_input),"p_dsp_ykyt_input type=b level=2"); // 增加遥控、遥调（YKYT）投入允许
    defineSignalIn((Component *)dp, (void**)&(dp->dev_mode), "dev_mode type=b level=3");
    
    // 进程监视
    linkSignalOutWithPtr((Component *)dp,(void *)&(dp->timer_beat),"B??.master.dnp30_run_cnt");
    defineSignalOut((Component*)dp,(void*)&(dp->set_time_count),"set_time_count type=i level=4"); // 拉给对时程序，使“对时异常”恢复
    defineSignalOut((Component*)dp,(void*)&(dp->real_delay_meas),"real_delay_meas type=iu level=4"); //实际延迟测量ms 
    defineSignalOut((Component *)dp, (void *)&dp->to_dsp_bs_timeout, "dsp_bs_timeout type=lu level=3");
    defineSignalOut((Component *)dp, (void *)&dp->to_dsp_do_val, "dsp_do_val type=i level=3");
    defineSignalOut((Component *)dp, (void *)&dp->soe_sync_err, "soe_sync_err type=c level=3"); 

    // parameter
    defineParameter((Component*)dp,&(dp->remote_modify_set),"remote_modify_set type=b min=0 max=1 option=1 default=1");
    defineParameter((Component*)dp,&(dp->remote_control_vlink),"remote_control_goose type=b min=0 max=1 option=1 default=1");
    defineParameter((Component*)dp,&(dp->remote_control_setno),"remote_control_setno type=b min=0 max=1 option=1 default=1");
    defineParameter((Component*)dp,&(dp->std_time_src),"std_time_src type=sl default=0 list=硬对时 软对时 扩展对时");
    defineParameter((Component*)dp,&(dp->sync_time_compensate),"sync_time_compensate type=i min=-32000 max=32000 option=1 default=200"); // 对时误差补偿
    defineParameter((Component*)dp,&(dp->class_use_map_not_set),"class_use_map_not_set type=b min=0 max=1 option=1 default=1"); 

    /*定义主站连接模式*/
    defineParameter((Component*)dp,&(dp->master_conn_mode),"master_conn_mode type=sl default=1 option=1 list=单连接 多连接");   
    defineParameter((Component *)dp, &(dp->analogChgThreshold), "analogChgThreshold type=iu default=100 option=1");
    defineParameterWithCallback((Component *)dp, &(dp->delayMeas), "delayMeas type=iu min=0 max=65535 option=1 default=0", (void*)DNP30_SetDelayMeas, dp); //延迟测量
    defineParameterWithCallback((Component *)dp, &(dp->dnp_pps_tics_avg), "dnp_pps_tics_avg type=lu min=0 max=4294967295 option=1", (void*)DNP3_set_pps_tick_avg, dp); 
    // defineParameter((Component *)dp, &(dp->ctrl_bs_timeout), "ctrl_bs_timeout type=iu min=0 max=60000 option=1 default=4000");
    // defineParameter((Component *)dp, &(dp->ctrl_bs_mode), "ctrl_bs_mode type=sl default=1 list=non-interlocking Interlocking_per_object Global_interlocking");
    
    //带回调方式
    defineParameterWithCallback((Component *)dp, &(dp->ctrl_bs_mode), "ctrl_bs_mode type=sl default=0 list=NonInterlocking SignalInterlocking  GlobalInterlocking", (void*)DNP30_ctrl_bs_callback, dp);
    defineParameterWithCallback((Component*)dp, (void*)&(dp->time_zone_hour),"time_zone_hour type=c min=-24 max=24 option=1 default=8", (void*)(newTimeZoneCal), dp);
    defineParameterWithCallback((Component*)dp, (void*)&(dp->time_zone_minute),"time_zone_minute type=c min=-60 max=60 option=1 default=0", (void*)(newTimeZoneCal), dp);
    // defineParameterWithCallback((Component *)dp, &(dp->master_multi_conn_mode), "master_multi_conn_mode type=sl default=0 list=forwardAllConn forwardLatestConn", (void*)DNP30_multi_conn_callback, dp);

    // 引用表参数
    //动作报告引用表
    defineParameterWithCallback((Component*)dp,&(dp->trip_refer_table),"trip_refer_table type=s",(void*)(newLinkInPtrTripVar),dp);
    //自检报告引用表
    defineParameterWithCallback((Component*)dp,&(dp->selfsuperv_refer_table),"selfsuperv_refer_table type=s",(void*)(newLinkInPtrSelfsupervVar),dp);
    //变位报告引用表
    defineParameterWithCallback((Component*)dp,&(dp->binchg_refer_table),"binchg_refer_table type=s",(void*)(newLinkInPtrBinchgVar),dp);
    //遥测引用表
    defineParameterWithCallback((Component*)dp,&(dp->telemeter_refer_table),"telemeter_refer_table type=s",(void*)(newLinkInPtrTelemeterVar),dp);
    //遥控引用表
    defineParameterWithCallback((Component*)dp,&(dp->telectrl_refer_table),"telectrl_refer_table type=s",(void*)(newLinkPtrTelectrlVar),dp);
    //遥调引用表
    defineParameterWithCallback((Component*)dp,&(dp->teleregulate_refer_table),"teleregulate_refer_table type=s option=1",(void*)(newLinkInPtrTeleregulateVar),dp);

    defineParameterWithCallback((Component*)dp,&(dp->analog_title_refer_table),"analog_title_refer_table type=s option=1",NULL,dp);
    //模拟量引用表
    defineParameterWithCallback((Component*)dp,&(dp->analog_refer_table),"analog_refer_table type=s option=1",(void*)(newLinkInPtrAnalogVar),dp);
    //故障信息引用表
    defineParameterWithCallback((Component*)dp,&(dp->fault_info_refer_table),"fault_info_refer_table type=s option=1",(void*)(newLinkInPtrFaultInfoVar),dp);
    //出口引用表
    defineParameterWithCallback((Component*)dp,&(dp->export_refer_table),"export_refer_table type=s",(void*)(newLinkPtrExportlVar),dp);



    // output
    for(i=0;i<EXTERN_CMD_NUM;i++)
    {
        sprintf(str,"extern_cmd%d type=b level=3",i+1);
        defineSignalOut((Component*)dp,&(dp->extern_cmd[i]),str);
    }   
    
    //对时差值
    sprintf(str,"diff_time type=lu level=3 unit=ms");
    defineSignalOut((Component*)dp,&(dp->diff_time),str);
    

	strcpy(dp->dnp_ver, dnp_ver);
    defineConstSignalOut((Component *)dp,(void *)(dp->dnp_ver), "dnp_version type=p level=s");
	
    if(newSramFileCreate(dp)<0)
    {
        DNP_DEBUG("ERROR: DNP30 newSramFileCreate error!\n");
        return NULL;
    }   
    
    // 线程池初始化，允许最小连接COMM_CONNECT_MAX个客户端，最大可以达到2倍
    // 增加两个空闲线程，用来作为扩展命令的输出
    dp->p_thread_pool = threadpool_init(COMM_CONNECT_MAX, COMM_CONNECT_MAX*2);
    if(!dp->p_thread_pool)
    {
        DNP_DEBUG("ERROR: DNP30 could not init threadpool\n");
        return NULL;
    } 
	
    newUart((Component*)dp);
    newNetDnp(dp);
	
    if(newAppDnp(dp)<0)
    {
        DNP_DEBUG("ERROR: DNP30 newAppDnp error!\n");
        return NULL;
    }

    dp->sys_to_app.p_devicedesc = (DEVICEDESC*)dp->sys_to_app.devicedesc_buf;

    return (DNP30 *)dp;
}

#ifdef _SYSMONITOR
static void sys_monitor_th(DNP30 *dp)
{
    (void)dp;

    DNP_DEBUG("Startup sys_monitor thread");
    pid_t pid = getpid();
    int interval = 1; // 监控间隔（秒）
    monitor_threads(pid, interval);
    DNP_DEBUG("Close sys_monitor thread");
}
#endif


// Dnp30元件的初始化函数，被其他的初始化控制任务调用
int initDnp30(DNP30 *dp)
{   
    dp->init_start = 1;
    dp->multi_delay_time = 300; //ms

    if(initIec103Desc(dp)<0)
    {
        DNP_DEBUG("ERROR: DNP30 Component initIec103Desc failed\n");
        return -1;
    }

    if(initSramFileGetContent(dp)<0)
    {
        DNP_DEBUG("ERROR: DNP30 Component initSramFileGetContent failed\n");
        return -1;
    }

    // pDnp30->last_dev_mode = 255;

    initDnpMap(dp); 
    initAppDnp(dp);

//     /*活动的DNP连接链表*/
//     dp->active_dnp_connection = listCreate();  
//     /*共享事件链表*/
// #if ENABLE_SHARED_EVENT_BUFF
//     dp->shared_ev_buff.ev_list = createListBuf(APPEND, 1024);
// #endif

    //soe同步
    create_udp_server(dp, SOE_SYNC_SERVER_PORT);
    SETTING IPset =  *getSettingInfoByName("B01.Dnp30.opposite_ip");
    VALUE IPval = *getDeviceSettingValue(IPset.grp, IPset.section, IPset.inf);
    DNP_DEBUG("type[%u] f_val[%f]", IPval.type, IPval.value.f_value);
    UINT32 ip = (Uint32)IPval.value.f_value;
    sprintf(dp->opposite_ip, "%d.%d.%d.%d", (ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff);
    DNP_DEBUG("opposite ip[%s]", dp->opposite_ip);
    create_udp_client(dp->opposite_ip, SOE_SYNC_SERVER_PORT);


    getInVarVal((void *)pDnp30->dev_mode);
    if((*pDnp30->dev_mode) == MASTER_MODE)
    {
        dp->last_dev_mode = *pDnp30->dev_mode;
    }
    else
    {
        dp->last_dev_mode = 0xff;
    }
    DNP_DEBUG("dp->last_dev_mode: %d", dp->last_dev_mode);

    if(newThread(0,30,linkProcess,dp))
    {
        DNP_DEBUG("ERROR: DNP30 Component linkProcess failed\n");
        return -1;
    }

// #if ENABLE_SHARED_EVENT_BUFF
//     if(newThread(0,30,DNP30_detectEventTask,dp))
//     {
//         DNP_DEBUG("ERROR: DNP30 Component detectEventTask failed\n");
//         return -1;
//     }
// #endif

#if ENABLE_LOG
    char cmd[128] = {0};
    char *dir_path = "/home/wave/log";
    snprintf(cmd, sizeof(cmd), "mkdir -p %s", dir_path);
    if (system(cmd) != 0) {
        perror("创建目录失败！\n");
        return 1;
    }
    log_add_fp(NULL, LOG_TRACE);
#endif

    // pthread_mutex_init(&dp->unsolistic_lock, NULL);
    
    addTimerTask(TIMER_MS,(void*)timerTask,dp);

#ifdef _SYSMONITOR
    // newThread(0, 50, sys_monitor_th, NULL);
#endif

    return 1;
}

void linkProcess(DNP30 *dp)
{
    (void)dp;

    while(1)
    {
        fd103Select();
    }   
}

#if 0
static void DNP30_detectEventHandler(DNP *dnp, Uint16 *p_sram_rpt_addr, EVENT_CONTENT *p_event_rpt, Uint8 evType)
{
    Uint8 lv_class,lv_unso;
    Uint16 act_index=0;
    Uint16 *p_item_index;
    UNS_ITEM lv_uns_item;
    float   lv_analog=0,telemeter_diff=0;
    ITEM_INFO *p_item;
    int ret;
    soe_sync_item   sync_soe_item;

    switch (evType)
    {
    case 0: p_item_index = dnp_map[dnp->map_index].p_selfsuperv_item_index; break;
    case 1: p_item_index = dnp_map[dnp->map_index].p_binchg_item_index;     break;
    case 2: p_item_index = dnp_map[dnp->map_index].p_trip_item_index;       break;
    default:
        break;
    }

    act_index = p_item_index[p_event_rpt->item_index];
    TRACE_NET("act_index[%u] dnp_map[dnp->map_index].bi_item.num[%u]", act_index, dnp_map[dnp->map_index].bi_item.num);
    if(act_index>=dnp_map[dnp->map_index].bi_item.num)
    {
        return;
    }

    lv_class = dnp->p_bi_class[act_index];      //哪一类数据
    lv_unso = dnp_map[dnp->map_index].bi_item.item[act_index].unso; //数据点是否支持突发

    if((lv_class<1)||(lv_class>3))
    {
        return;
    }
    TRACE_NET("valid[%d]", dnp_map[dnp->map_index].bi_item.item[act_index].valid);
    if(dnp_map[dnp->map_index].bi_item.item[act_index].valid==0)
    {
        return;
    }

    memset(&lv_uns_item, 0, sizeof(lv_uns_item));
    strcpy(lv_uns_item.name, dnp_map[dnp->map_index].bi_item.item[act_index].p_signal_desc->name);
    lv_uns_item.index = act_index + dnp->di_start_seq;   //+1000
    // lv_uns_item.index = dnp_map[dnp->map_index].bi_item.item[act_index].point;
    lv_uns_item.type = UNS_SOE_TYPE;
    lv_uns_item.class = lv_class;
    lv_uns_item.unso = lv_unso;
    lv_uns_item.value = p_event_rpt->value&0x01;

    //clay
    lv_uns_item.kind = evType;
    lv_uns_item.addr = *(p_sram_rpt_addr);

    //时间信息
    lv_uns_item.new_time_val.tv_sec = p_event_rpt->rpt_time_s;
    lv_uns_item.new_time_val.tv_usec = p_event_rpt->rpt_time_ms*1000;
    lv_uns_item.new_time_val.tv_sec += 28800;

    if((DNP_compareSOE(&dnp->suspend_SOE_Vector, lv_uns_item) == 1) &&
        (DNP_compareSOE(&dnp->confirm_SOE_Vector, lv_uns_item) == 1))
    {
        DNP_DEBUG("SOE IS EXIST"); 
        return;
    }
    else
    {
        memset(&sync_soe_item, 0, sizeof(sync_soe_item));
        strcpy(sync_soe_item.soe_name, dnp_map[dnp->map_index].bi_item.item[act_index].p_signal_desc->name);
        sync_soe_item.soe_index = lv_uns_item.index;
        sync_soe_item.soe_sec = lv_uns_item.new_time_val.tv_sec;
        sync_soe_item.soe_usec = lv_uns_item.new_time_val.tv_usec;
        sync_soe_item.soe_val = lv_uns_item.value;
        sync_soe_item.soe_kind = TI_SOE_SUSPEND;

        //发送挂起的soe到备机
        Uint8 type;
        switch (evType)
        {
        case 0: type = SOE_TYPE_SELFSUPERV; break;
        case 1: type = SOE_TYPE_BINCHG;     break;
        case 2: type = SOE_TYPE_TRIP;       break;
        default: type = 0xff;               break;
        }
        if (1)  //*pDnp30->dev_mode == 1
        {
            sync_soe_to_standby(TI_SOE_SUSPEND, type, dnp->console_index, 1, sync_soe_item);
        }
    }
    ret = AddOneUnsToList(dnp, &lv_uns_item);
    dnp->buf_num = dnp->event_list_buf->buf_num;
    if(ret<0)
    {
        TRACE_NET("DNP 缓存溢出\n");
        dnp->buffer_overflow = 1;
        return;
    }
    else
    {
        dnp->buffer_overflow = 0;
        dnp->bi_chg_num++;
        if(lv_class==1)
        {
            dnp->class1_num++;
        }
        else if(lv_class==2)
        {
            dnp->class2_num++;
        }
        else
        {
            dnp->class3_num++;
        }
    } 

    if((dnp->suspend_SOE_Vector.soe_cnt > 0) && (dnp->confirm_SOE_Vector.soe_cnt > 0))
    {
        /*这部分代码只有在切换主备的是否才会执行*/
        DNP_clearSOEVector(dnp);
        /*和平台事件地址同步*/
        dnp->last_dnp_trip_addr = pDnp30->p_sram_trip_file->header.rpt_addr;
        dnp->last_dnp_selfsuperv_addr = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
        dnp->last_dnp_binchg_addr = pDnp30->p_sram_binchg_file->header.rpt_addr;
        sync_fini_ack(dnp->console_index);
    }
}

/**
 * @brief   探测事件任务
 */
void DNP30_detectEventTask(void *CTX)
{
    DNP30 *dp = (DNP30 *)CTX;
    struct sShared_EVbuff *ptrEvbuff = &dp->shared_ev_buff;
    EVENT_FILE *sram_event_file=NULL;
    EVENT_CONTENT *p_event_rpt=NULL;
    DNP *dnp;
    listNode *node;
    listIter *iter;
    Uint8 refer_table_num;
    Uint16 *p_sram_rpt_addr;
    Uint8 i;
    TRACE_EXCEPTION_PRINT("Detect Event Task Startup");
    for (;;)
    {
        if(ptrEvbuff->ev_list->buf_num >= ptrEvbuff->ev_list->max_buf)
        {
            TRACE_EXCEPTION_PRINT("Event buffer overflow");
            continue;
        }
        for(i=0;i<3;i++)
        {
            if(i==0)
            {
                p_sram_rpt_addr = ptrEvbuff->selfcheck_ev_addr;
                sram_event_file = pDnp30->p_sram_selfsuperv_file;
                refer_table_num = pDnp30->selfsuperv_refer_table->num;          //自检引用表数量
            }
            else if(i==1)
            {
                p_sram_rpt_addr = dnp->p_sram_dnp_binchg_addr;
                sram_event_file = pDnp30->p_sram_binchg_file;
                refer_table_num = pDnp30->binchg_refer_table->num;             //变位引用表数量
            }
            else
            {
                p_sram_rpt_addr = dnp->p_sram_dnp_trip_addr;
                sram_event_file = pDnp30->p_sram_trip_file;
                refer_table_num = pDnp30->trip_refer_table->num;                //动作引用表数量
            }

            while((*p_sram_rpt_addr)!=sram_event_file->header.rpt_addr)
            {
                p_event_rpt = &(sram_event_file->content[*p_sram_rpt_addr]);

                if(p_event_rpt->item_index>=refer_table_num)            //检查引用表数量是否超范围
                {
                    *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
                    continue;
                }
                
                TRACE_EXCEPTION_PRINT("process event");

                // if (dp->master_multi_conn_mode == FORWARD_ALL_MASTER_CONN)  /*转发给全部连接*/
                // {
                //     TRACE_EXCEPTION_PRINT("sent to multiple connections");
                //     /* code */
                //     if ((dp->active_dnp_connection != NULL) && (dp->active_dnp_connection->len > 0))
                //     {
                //         /* code */
                //         // iter = listGetIterator(dp->active_dnp_connection, AL_START_TAIL);
                //         // while ((node=listNext(iter)))
                //         // {
                //         //     /* code */
                //         //     dnp = *(DNP **)node->value;
                //         //     DNP30_detectEventHandler(dnp, p_sram_rpt_addr, p_event_rpt, i);
                //         // }
                //     }
                // }
                // else    /*转发给最后一个连接*/
                // {
                //     TRACE_EXCEPTION_PRINT("sent to a single connection");
                //     // if(dp->active_dnp_connection != NULL)
                //     // {
                //     //     node = listLast(dp->active_dnp_connection);
                //     //     if(node != NULL)
                //     //     {
                //     //         dnp = *(DNP **)node->value;
                //     //         DNP30_detectEventHandler(dnp, p_sram_rpt_addr, p_event_rpt, i);
                //     //     }
                //     // }
                // }
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);

            }
        }
    }
    TRACE_EXCEPTION_PRINT("exit detect event task");
    return;
}
#endif


void timerTask(DNP30 *dp)
{
    int i,ret;
    Uint8 send_buf[1];
    DNP *p_add_dnp;
    
    // 判断串口规约是否是DNP
    // checkUartProtocol();

    //根据设备模式设置IP地址
    SETTING set[3];
    VALUE setval[3];
    
    getInVarVal((void *)pDnp30->dev_mode);
    // if(dp->dev_mode_changer != 0xff)
    // {
    //     if((*dp->dev_mode) != dp->last_dev_mode)
    //         dp->dev_mode_changer = 1;
    //     else
    //         dp->dev_mode_changer = 0;
    // }
    // else
    // {
    //     dp->dev_mode_changer = 0;
    // }

#if 1
    //根据主备状态关闭或者开启网卡
    if((pDnp30->last_dev_mode != *pDnp30->dev_mode))        //(pDnp30->last_dev_mode != *pDnp30->dev_mode)
    {
        set[0] = *getSettingInfoByName("B01.Iec103.iec103_ip2_use"); //B网
        set[1] = *getSettingInfoByName("B01.Iec103.iec103_ip3_use"); //C网
        set[2] = *getSettingInfoByName("B01.Iec103.iec103_ip4_use"); //D网
        
        // if(set[0] && set[1])
        // {
            DNP_DEBUG("GET SET VAL");
            DNP_DEBUG("NETB %d %d %d", set[0].grp, set[0].section, set[0].inf);
            setval[0] = *getDeviceSettingValue(set[0].grp, set[0].section, set[0].inf);

            DNP_DEBUG("NETC %d %d %d", set[1].grp, set[1].section, set[1].inf);
            setval[1] = *getDeviceSettingValue(set[1].grp, set[1].section, set[1].inf);

            DNP_DEBUG("NETD %d %d %d", set[2].grp, set[2].section, set[2].inf);
            setval[2] = *getDeviceSettingValue(set[2].grp, set[2].section, set[2].inf);

            // if(setval[0] && setval[1])
            // {
                DNP_DEBUG(" SET VAL");

                // DNP_DEBUG("S: BNET type = %d val = %ld", setval[0].type, setval[0].value.f_value);
                // DNP_DEBUG("S: CNET type = %d val = %ld", setval[1].type, setval[1].value.f_value);
                
                DNP_DEBUG(">> Mode %d", *pDnp30->dev_mode);
                

                if(((*pDnp30->dev_mode) == SLAVE_MODE))
                {
                    DNP_DEBUG(">> Slave Mode %d", *pDnp30->dev_mode);
                    // system("ip link set eth1 down");
                    // system("ip link set eth2 down");
                    // system("ip link set eth3 down");
                    setval[0].value.f_value = 0;
                    setval[1].value.f_value = 0;
                    setval[2].value.f_value = 0;
                    for ( i = 0; i < COMM_CONNECT_MAX; i++)     //扫描全部控制台, 关闭全部激活控制台
                    {
                        p_add_dnp = &app_dnp[i];
                        if(p_add_dnp->active == 0) continue;
                        log_trace("Connection closed due to active-standby switchover");
                        dnpCloseTcpConsole(&tcp_console[i]);
                    }
                    dnpCloseTcpListen();
                }
                else
                {
                    DNP_DEBUG(">> Master Mode %d", *pDnp30->dev_mode);
                    // system("ip link set eth1 up");
                    // system("ip link set eth2 up");
                    // system("ip link set eth3 up");
                    setval[0].value.f_value = 1;
                    setval[1].value.f_value = 1;
                    setval[2].value.f_value = 1;
                    dnpRestartSocket(); 
                }

                setDeviceSettingValue(set[0].grp, set[0].section, set[0].inf, &setval[0]);
                setDeviceSettingValue(set[1].grp, set[1].section, set[1].inf, &setval[1]);
                setDeviceSettingValue(set[2].grp, set[2].section, set[2].inf, &setval[2]);
                saveSettingValue(1);


                // DNP_DEBUG("E: BNET type = %d val = %ld", setval[0].type, setval[0].value.f_value);
                // DNP_DEBUG("E: CNET type = %d val = %ld", setval[1].type, setval[1].value.f_value);
            // }
            // else
            // {
            //     DNP_DEBUG("Get Setting Value fail");
            // }
        // }
        // else
        // {
        //     DNP_DEBUG("Get Setting info fail");
        // }
        pDnp30->last_dev_mode = *pDnp30->dev_mode;
    }
#endif

    if (dp->event_wave_syn != *(dp->p_event_wave_syn)) 
    { 
        for (i = 0; i < COMM_CONNECT_MAX; i++)  
        {
            p_add_dnp = &(app_dnp[i]);
            *(p_add_dnp->p_sram_dnp_trip_addr) = pDnp30->p_sram_trip_file->header.rpt_addr; 
            *(p_add_dnp->p_sram_dnp_selfsuperv_addr) = pDnp30->p_sram_selfsuperv_file->header.rpt_addr; 
            *(p_add_dnp->p_sram_dnp_binchg_addr) = pDnp30->p_sram_binchg_file->header.rpt_addr;             
        }
        dp->event_wave_syn = *(dp->p_event_wave_syn); 
    } 

    //读取/proc/shmbus文件，获取B码pps_tick_avg
    if(dp->std_time_src == 0)
    {
        /*硬对时*/
        dp->rd_pps_tick_avg_cnt++;
        if((dp->rd_pps_tick_avg_cnt) >= 360)
        {
            dp->dnp_pps_tics_avg = read_file_with_cat("/proc/shmbus");
            if(dp->dnp_pps_tics_avg != 0)
            {
                SETTING set = *getSettingInfoByName("B01.Dnp30.dnp_pps_tics_avg");
                VALUE val;
                val.value.f_value = (double)dp->dnp_pps_tics_avg;
                TRACE_EXCEPTION_PRINT("write set: val = %.3f", val.value.f_value);
                setDeviceSettingValue(set.grp, set.section, set.inf, &val);
                saveSettingValue(1);
                dp->dnp_pps_tics_avg = (Uint32)val.value.f_value;
                ioctl(htm1_fd, SET_TIME_SET_AVG, &dp->dnp_pps_tics_avg);
            }
            else
            {
                TRACE_EXCEPTION_DNP30("read IRIGB fail");
            }
            dp->rd_pps_tick_avg_cnt = 0;
        }
    }
    else
    {
        SETTING set = *getSettingInfoByName("B01.Dnp30.dnp_pps_tics_avg");
        VALUE val = *getDeviceSettingValue(set.grp, set.section, set.inf);
        dp->dnp_pps_tics_avg = (Uint32)val.value.f_value;
        ioctl(htm1_fd, SET_TIME_SET_AVG, &dp->dnp_pps_tics_avg);
    }

    // 发送定时消息给各个线程
    send_buf[0] = MSG_TIME_TASK;
    for (i = 0; i < COMM_CONNECT_MAX; i++)  
    {
        p_add_dnp = &(app_dnp[i]);
        if(p_add_dnp->active==0)
            continue;

        ret = write(p_add_dnp->timer_pipe[1],send_buf,1);
        if(ret != 1)
        {
            DNP_DEBUG("timerTask:发往DNP线程500ms定时失败\n");
        }
    }

#if 0
    // 监听端口号改变后，断开所有连接，重新初始化
    if (dp->dnp_tcp_port_number != dp->dnp_tcp_port_number_old)
    {
        send_buf[0] = MSG_CLOSE_SOCKET;
        for (i = 0; i < MAXCONSOLE; i++)  
        {
            p_add_dnp = &(app_dnp[i]);
            if(p_add_dnp->active==0)
                continue;

            ret = write(p_add_dnp->timer_pipe[1],send_buf,1);
            if(ret != 1)
            {
                DNP_DEBUG("timerTask:发往DNP线程关闭连接失败\n");
            }
        }
        dp->dnp_tcp_port_number_old = dp->dnp_tcp_port_number;
        // dnpRestartSocket();
    }
#endif  

    // 监听端口号改变后，断开所有连接，重新初始化
    for ( i = 0; i < 4; i++)
    {
        if(dp->dnp_port[i] != dp->dnp_port_old[i])
        {
            send_buf[0] = MSG_CLOSE_SOCKET;
            int console_index = i * 4;
            int console_max = i * 4 + 4;
            for ( ; console_index < console_max; console_index++)
            {
                p_add_dnp = &(app_dnp[console_index]);
                if(p_add_dnp->active==0)
                    continue;

                ret = write(p_add_dnp->timer_pipe[1],send_buf,1);
                if(ret != 1)
                {
                    DNP_DEBUG("timerTask:发往DNP线程关闭连接失败\n");
                }
            }
            dp->dnp_port_old[i] = dp->dnp_port[i];
        }        
    }
        
    // 公共数据处理
    dp->timer_beat++;				// 进程监视,心跳计数器
	if((dp->timer_beat & 0x07) ==0)
    {   
        writeOutVarVal(&dp->timer_beat);
    } 

    return;
}
