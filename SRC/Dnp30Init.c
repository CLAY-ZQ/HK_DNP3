#include <sys/ioctl.h>
#include <stdio.h>
#include <time.h>

#include "uapcslave.h"
#include "Dnp30.h"



#define SET_TIME_SET_AVG        (_IO(41, 'h'))

extern void syncRemobeAddrList(Uint32 *newRemoteAddrList, Uint32 *oldRemoteAddrList); 
extern int DNP30_set_ai_start_seq(DNP30 *dp);
extern int DNP30_set_di_start_seq(DNP30 *dp);
extern int DNP30_set_do_start_seq(DNP30 *dp);
extern int DNP30_set_master_link_addr(DNP30 *dp);
extern int DNP30_set_slave_link_addr(DNP30 *dp);

int newAppDnp(DNP30 *dp)
{
    int i;
    char str[128];
    DNP *p_add_dnp;

    for ( i = 0; i < (MAXCONSOLE/4); i++)
    {
        sprintf(str,"DNP_master%d_AI_begin_seq type=iu min=0 max=65535 option=1 default=0",i+1);
        defineParameterWithCallback((Component*)dp, &(dp->dnp_ai_start_seq[i]), str, (void*)DNP30_set_ai_start_seq, dp);
        
        sprintf(str,"DNP_master%d_DI_begin_seq type=iu min=0 max=65535 option=1 default=0",i+1);
        defineParameterWithCallback((Component*)dp, &(dp->dnp_di_start_seq[i]), str, (void*)DNP30_set_di_start_seq, dp);
        
        sprintf(str,"DNP_master%d_DO_begin_seq type=iu min=0 max=65535 option=1 default=0",i+1);
        defineParameterWithCallback((Component*)dp, &(dp->dnp_do_start_seq[i]), str, (void*)DNP30_set_do_start_seq, dp);

        sprintf(str,"master_addr%d type=iu min=0 max=65519 default=1",i+1);
        defineParameterWithCallback((Component*)dp, &(dp->dnp_master_link_addr[i]), str, (void*)DNP30_set_master_link_addr, dp);

        sprintf(str,"slave_addr%d type=iu min=0 max=65519 default=2",i+1);
        defineParameterWithCallback((Component*)dp, &(dp->dnp_slave_link_addr[i]), str, (void*)DNP30_set_slave_link_addr, dp);
    }
    
    for(i=0;i<COMM_CONNECT_MAX;i++)
    {            
        p_add_dnp = &(app_dnp[i]);
        // Class for binary event data, 0 disables  建立连接前更改有效，建立连接后更改无效
        sprintf(str,"def_class_bi%d type=cu min=0 max=3 option=1 default=2",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->def_class_bi),str);

        // Class for analog event data, 0 disables 
        sprintf(str,"def_class_ai%d type=cu min=0 max=3 option=1 default=1",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->def_class_ai),str);
        
        // App link time-out, seconds;hidden if dretry set to 0        
        sprintf(str,"al_timeout%d type=cu min=1 max=30 option=1 default=3 unit=s",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->al_timeout),str);        
        
        // DNP3 address of the Master to send message to
        // sprintf(str,"master_addr%d type=iu min=0 max=65519 option=1 default=1",i+1);
        // defineParameter((Component*)dp,&(p_add_dnp->master_addr),str);

        // DNP3 address of slave
        // sprintf(str,"slave_addr%d type=iu min=0 max=65519 option=1 default=2",i+1);
        // defineParameter((Component*)dp,&(p_add_dnp->dnp_addr),str);

        // Dnp3 session custom map  0:default map
        sprintf(str,"map_index%d type=cu min=0 max=%d option=1 default=%d",i,DNP_MAP_NUM, (i/4));
        defineParameterWithCallback((Component*)dp,&(p_add_dnp->map_index),str,(void *)(verifyMap), p_add_dnp);

        // Enable unsolicited reporting
        sprintf(str,"unsol_en%d type=b min=0 max=1 option=1 default=1",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->unsol_en),str);
        
        // Unsolicited message confirm time-out, seconds
        // sprintf(str,"unsol_timeout%d type=cu min=1 max=50 option=1 default=5 unit=s",i+1);
        // defineParameter((Component*)dp,&(app_dnp[i].unsol_timeout),str);          
        
        // Unsolicited messages maximum retry attempts
        sprintf(str,"unsol_retry%d type=cu min=2 max=10 option=1 default=3",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->unsol_retry),str);
        
        // Unsolicited messages offline timeout, second
        sprintf(str,"unsol_offl_tout%d type=iu min=1 max=5000 option=1 default=60 unit=s",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->unsol_offl_tout),str);
        
        // Object1, default variation
        sprintf(str,"obj1_def_var%d type=sl min=0 max=1 option=1 default=1 list=1:BISingleBit 2:BIWithStatus",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->obj1_def_var),str);
        
        // Object2, default variation
        sprintf(str,"obj2_def_var%d type=sl min=0 max=2 option=1 default=1 \
        list=1:BIChWoutT 2:BIChWithAbsTime 3:BIChWithRelTime",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->obj2_def_var),str);
        
        //Object10, Binary Input Default Variation
        sprintf(str,"obj10_def_var%d type=sl min=0 max=1 option=1 default=2 list=1:BO 2:BOStatus",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->obj10_def_var),str);
                                
        // Object20, default variation
        /*sprintf(str,"obj20_def_var%d type=sl min=0 max=3 option=1 default=2 \
        list=1:BinCnt32 2:BinCnt16 5:BinCnt32WoutF 6:BinCnt16WoutF",i+1);
        defineParameter((Component*)dp,&(dnp[i].obj20_def_var),str);
        
        // Object22, default variation
        // sprintf(str,"obj22_def_var%d type=sl min=0 max=3 option=1 default=2 \
        // list=1:BinCnt32WoutT 2:BinCnt16WoutT 5:BinCnt32WithF 6:BinCnt16WithF",i+1);
        // defineParameter((Component*)dp,&(dnp[i].obj22_def_var),str);    */
                
        // Object30, Analog Input Default Variation
        sprintf(str,"obj30_def_var%d type=sl min=0 max=4 option=1 default=1 \
        list=1:AI32Int 2:AI16Int 3:AI32IntWoutF 4:AI16IntWoutF 5:AI32Flt",i+1);        
        defineParameter((Component*)dp,&(p_add_dnp->obj30_def_var),str);
                
        // Object32, default variation
        sprintf(str,"obj32_def_var%d type=sl min=0 max=2 option=1 default=0 \
        list=1:AI32IntEvWoutT 2:AI16IntEvWoutT 5:AI32FltEvWoutT",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->obj32_def_var),str);
        
        // Object40, default variation
        sprintf(str,"obj40_def_var%d type=sl min=0 max=2 option=1 default=0 \
        list=1:AO32Int 2:AO16Int 3:AO32Flt",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->obj40_def_var),str);
        
        // Select/Operate Timeout
        sprintf(str,"select_operate_timeout%d type=cu min=0 max=240 option=1 default=30 unit=s",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->select_operate_timeout), str);
                
        // Self Address Enable
        sprintf(str,"self_addr_en%d type=b min=0 max=1 option=1 default=0",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->self_addr_en), str);
         
        // Time-set request interval 
        sprintf(str,"time_synch_interval%d type=lu min=0 max=3600 option=1 default=120 unit=s",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->time_synch_interval), str);
             
        // Buf size
        sprintf(str,"buf_size%d type=iu min=0 max=5000 option=1 default=512",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->buf_size), str);

        // 冷启动
        sprintf(str,"disable_cold_restart%d type=b min=0 max=1 option=1 default=0",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->disable_cold_restart), str);

        // 禁止模拟量输出
        sprintf(str,"disable_analog_output%d type=b min=0 max=1 option=1 default=0",i+1);
        defineParameter((Component*)dp,&(p_add_dnp->disable_analog_output), str);
        
        // 客户端配置信息无效
        sprintf(str,"cfg_error%d type=b level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->cfg_error),  str);
        
        // 输出客户端的信息
        sprintf(str,"print_app_info_cnt%d type=cu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->print_app_info_cnt),  str);

        // 超级终端打印接收、发送报文
        sprintf(str,"print_rpt%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->print_rpt),  str);
        
        sprintf(str,"buffer_overflow%d type=b level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->buffer_overflow),  str);

        // 缓存空间
        sprintf(str,"buf_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->buf_num),  str);      
        
        // class1
        sprintf(str,"class1_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->class1_num),  str);    
        
        // class2
        sprintf(str,"class2_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->class2_num),  str);  
        
        // class3
        sprintf(str,"class3_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->class3_num),  str);    
        
        // bi_chg_num
        sprintf(str,"bi_chg_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->bi_chg_num),  str); 
        
        // ai_chg_num
        sprintf(str,"ai_chg_num%d type=iu level=3",i+1);
        defineSignalOut((Component*)dp,(void*)&(p_add_dnp->ai_chg_num),  str); 

    }
    return 0;
}

//--------------------------------------------------------------------
//   Function: dnpResetFlag
//   Input: DNP *dnp:
//   Output: void
//   Return: int: 程序执行结果
//   Description: 复位链路的时候清除变量和缓存
//   ModifyTime    Reason
//--------------------------------------------------------------------
int dnpResetFlag(DNP *dnp)
{    
    int i;
    
    // 优先级处理   
    for (i = 0; i < MAX_DNP_REQ_DO_COPY; i++)
    {
        dnp->dnp_req_do_stack[i].request_flag = 0;
        dnp->dnp_req_do_stack[i].end_flag = 0;
    }
    dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;//当前要处理的数据清空
    dnp->dnp_cur_do_less_priority = DNP_NO_DO_NEED_PROCESS;//低优先栈清空    
    
    // 链路层
    dnp->dnp_receive_first_fcv_flag = 0;    // 清标识
    dnp->dnp_fcb_last = 0;                  // 复位之后下一帧必为1    
    dnp->dnp_device_restart_flag = 1;       // 装置复位标志
    dnp->dnp_receive_rest_link_flag = 0;    // 接收到复位链路标志 
    dnp->dl_overtime_cnt = 0;               // 链路层超时计数器
    dnp->send_reset_flag = 0;               // 已发送复位链路报文
	dnp->link_status_req_flag = 0;	        // 召唤链路状态标志
    
    // 应用层
	dnp->rec_broadcast_flag = 0;
    dnp->dnp_broadcast_frame_flag = 0;      // 广播标志
    dnp->dnp_first_app_frame_flag = 0;      // 第一帧应用层数据标志
    dnp->dnp_request_apconfirm_flag = 0;    // 需要应用层确认标志
    dnp->dnp_app_resend_flag = 0;           // 应用层重发标志
    dnp->dnp_receive_first_app_flag = 0;    // 收到应用层数据
    dnp->dnp_cold_restart_flag = 0;         // 冷启动标志        
    dnp->ap_len= 0;                         // 应用层长度            
    dnp->ap_cur_len= 0;                     // 应用层已发送长度   
    dnp->saved_ap_len= 0;                   // 应用层保存长度   
    dnp->sol_overtime_cnt = 0;              // 非突发报文应用层超时计数器
    dnp->unsol_overtime_cnt = 0;            // 突发报文超时计数器
    dnp->unsol_retry_cnt = 0;               // 突发报文重发次数计数器
    dnp->rec_init_null_uns_con = 0;         // 初始突发报文发送标志
    dnp->record_time_flag = 0;              // 对时标志
    dnp->timesyn_interval_cnt = 2;          // 保证通讯连接后发送对时请求
    memset(&(dnp->telectrl_check), 0, sizeof(DNP_TELE_CHECK_STR));
    dnp->telectrl_check.remote_ctrl_index = 255;
    // dnp->bs_remote_ctrl_list = listCreate();

    // 同步旧值
    dnp->event_rpt_cleared = *(pDnp30->p_event_rpt_cleared);    // 清报文标志
    dnp->dnp_addr_old = dnp->dnp_addr;                          // 本地地址
    dnp->master_addr_old = dnp->master_addr;                    // 主站地址
    dnp->master_ip_old = dnp->master_ip;                        // 主站IP地址
    //syncRemobeAddrList(dnp->master_ip, dnp->master_ip_old);
    dnp->unsol_en_old = dnp->unsol_en;                          // 突发报文使能
    dnp->en_class1_unsol = 1;                                    // 一级数据使能
    dnp->en_class2_unsol = 1;                                    // 二级数据使能
    dnp->en_class3_unsol = 1;                                    // 三级数据使能
    dnp->dnp_seq_unsol_last = 0xff;                             // 非突发报文序号
    dnp->dnp_seq_sol_last = 0xff;                               // 突发报文序号
    dnp->print_app_info_cnt_old = dnp->print_app_info_cnt;      // 打印点表信息
    dnp->print_rpt = 0;                                         // 打印通信报文标志     

    // 清事件缓存
    dnpDelEventBuf(dnp);

    // 清发送缓存
    pthread_mutex_lock(&(dnp->l1_mutex));
    delListBuflAll(dnp->l1_list_buf);
    pthread_mutex_unlock(&(dnp->l1_mutex));
    dnp->buffer_overflow = 0;
    
    // 初始状态需要根据突发报文使能定值确定
    if (dnp->unsol_en_old == 0)
        dnp->rec_init_null_uns_con = 1;

    dnp->cur_state = APP_STATE_IDLE;   
    
    for (i=0; i<3; i++)
    {
        dnp->class_in_buf[i] = 0;
    }

    // DNP_DEBUG("dev_mode_changer[%u]", pDnp30->dev_mode_changer);
    // if(pDnp30->dev_mode_changer == 0)       //如果设备主备机模式没有变化，则同步SOE
    // {
    //     // *(dnp->p_sram_dnp_trip_addr) = pDnp30->p_sram_trip_file->header.rpt_addr;
    //     // *(dnp->p_sram_dnp_selfsuperv_addr) = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
    //     // *(dnp->p_sram_dnp_binchg_addr) = pDnp30->p_sram_binchg_file->header.rpt_addr;
    //     *(dnp->p_sram_dnp_trip_addr) = pDnp30->last_dnp_trip_addr;
    //     *(dnp->p_sram_dnp_selfsuperv_addr) = pDnp30->last_dnp_selfsuperv_addr;
    //     *(dnp->p_sram_dnp_binchg_addr) = pDnp30->last_dnp_binchg_addr;
    // }
    
    if(pDnp30->master_conn_mode == 1)
    {
        *(dnp->p_sram_dnp_trip_addr) = dnp->last_dnp_trip_addr;
        *(dnp->p_sram_dnp_selfsuperv_addr) = dnp->last_dnp_selfsuperv_addr;
        *(dnp->p_sram_dnp_binchg_addr) = dnp->last_dnp_binchg_addr;
    }
    return 0;
}

int initAppDnp(DNP30 *dp)
{
    int i,ret;    
    char lv_char_buffer[NAME_STRING_LEN];
    SETTING *lv_p_setting;
    DNP *p_add_dnp;

// #if ENABLE_SHARED_EVENT_BUFF
//     dp->shared_ev_buff.trip_ev_addr = dp->p_sram_trip_file->header.rpt_addr;
//     dp->shared_ev_buff.selfcheck_ev_addr = dp->p_sram_selfsuperv_file->header.rpt_addr;
//     dp->shared_ev_buff.binchg_ev_addr = dp->p_sram_binchg_file->header.rpt_addr;
// #endif
    
    for (i = 0; i < COMM_CONNECT_MAX; i++)  
    {
        p_add_dnp = &(app_dnp[i]);
        verifyMap(p_add_dnp); 

        // 初始化变量
        p_add_dnp->active = 0;       
        p_add_dnp->map_old = -1;          
        p_add_dnp->port = i;    
        
        // 同步报文指针
        p_add_dnp->p_sram_dnp_trip_addr = sram_dnp_trip_addr+i;
        p_add_dnp->last_dnp_trip_addr = dp->p_sram_trip_file->header.rpt_addr;

        p_add_dnp->p_sram_dnp_selfsuperv_addr = sram_dnp_selfsuperv_addr+i;
        p_add_dnp->last_dnp_selfsuperv_addr = dp->p_sram_selfsuperv_file->header.rpt_addr;

        p_add_dnp->p_sram_dnp_binchg_addr = sram_dnp_binchg_addr+i;
        p_add_dnp->last_dnp_binchg_addr = dp->p_sram_binchg_file->header.rpt_addr;

        //soe同步，每个客户端各自维护
        // p_add_dnp->suspend_sync_soe_list = listCreate();
        // p_add_dnp->confirm_sync_soe_list = listCreate();

        p_add_dnp->suspend_SOE_Vector.soe_cnt = 0;
        memset(p_add_dnp->suspend_SOE_Vector.soe, 0, sizeof(soe_sync_item) * SOE_MAX_NUM);
        p_add_dnp->confirm_SOE_Vector.soe_cnt = 0;
        memset(p_add_dnp->confirm_SOE_Vector.soe, 0, sizeof(soe_sync_item) * SOE_MAX_NUM);
        
        ret = pipe(p_add_dnp->timer_pipe);
        if(ret < 0)
		{
			DNP_DEBUG("init time_pipe failed");	
			return NORMAL_ERROR;
		}              
        
        p_add_dnp->l1_list_buf = createListBuf(APPEND,LIST_BUF_FRAME_NUM_MAX);
        if(p_add_dnp->l1_list_buf==NULL)
        {
            DNP_DEBUG("ERROR: DNP createListBuf l1_list_buf error!\n");
            return -1;
        }
        pthread_mutex_init(&(p_add_dnp->l1_mutex),NULL);        
        pthread_mutex_init(&(p_add_dnp->msg_send_mutex),NULL);
        
        p_add_dnp->event_list_buf = createListBuf(APPEND,UNS_LIST_BUF_NUM);
        if(p_add_dnp->event_list_buf==NULL)
        {
            DNP_DEBUG("ERROR: DNP createListBuf soe_list_buf error!\n");
            return -1;
        }
        
        p_add_dnp->sol_present_list_buf = createListBuf(APPEND,UNS_LIST_BUF_NUM);
        if(p_add_dnp->sol_present_list_buf==NULL)
        {
            DNP_DEBUG("ERROR: DNP createListBuf soe_list_buf error!\n");
            return -1;
        }  

        //clay
        p_add_dnp->bs_remote_ctrl_list = listCreate();
    }

    // 远方修改定值所在的索引
    snprintf(lv_char_buffer, NAME_STRING_LEN, "B%02d.Dnp30.remote_modify_set", mcpu_address);
    lv_p_setting = getSettingInfoByName(lv_char_buffer);
    if ((lv_p_setting != NULL) && (lv_p_setting->grp != 0))
    {
        dp->remote_modify_set_info.grp = lv_p_setting->grp;
        dp->remote_modify_set_info.inf = lv_p_setting->grp;
    }
    else
    {
        dp->remote_modify_set_info.grp = 0;
        dp->remote_modify_set_info.inf = 0;
    }
    
    // 远方控制压板所在的索引
    snprintf(lv_char_buffer, NAME_STRING_LEN, "B%02d.Dnp30.remote_control_goose", mcpu_address);
    lv_p_setting = getSettingInfoByName(lv_char_buffer);
    if ((lv_p_setting != NULL) && (lv_p_setting->grp != 0))
    {
        dp->remote_control_goose_info.grp = lv_p_setting->grp;
        dp->remote_control_goose_info.inf = lv_p_setting->grp;
    }
    else
    {
        dp->remote_control_goose_info.grp = 0;
        dp->remote_control_goose_info.inf = 0;
    }

    // 远方控制定值区所在的索引
    snprintf(lv_char_buffer, NAME_STRING_LEN, "B%02d.Dnp30.remote_control_setno", mcpu_address);
    lv_p_setting = getSettingInfoByName(lv_char_buffer);
    if ((lv_p_setting != NULL) && (lv_p_setting->grp != 0))
    {
        dp->remote_control_setno_info.grp = lv_p_setting->grp;
        dp->remote_control_setno_info.inf = lv_p_setting->grp;
    }
    else
    {
        dp->remote_control_setno_info.grp = 0;
        dp->remote_control_setno_info.inf = 0;
    }

    // 定值区号所在的索引
    snprintf(lv_char_buffer, NAME_STRING_LEN, "B%02d.MACRO_SECTION", mcpu_address);
    lv_p_setting = getSettingInfoByName(lv_char_buffer);
    if ((lv_p_setting != NULL) && (lv_p_setting->grp != 0))
    {
        dp->macro_section_info.grp = lv_p_setting->grp;
        dp->macro_section_info.inf = lv_p_setting->grp;
    }
    else
    {
        dp->macro_section_info.grp = 0;
        dp->macro_section_info.inf = 0;
    }

    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------------------
//   Function: newTimeZoneCal
//      Input: DYNAREC * dp
//     Output: DYNAREC * dp
//     Return: int : 函数执行情况
//Description: 时区处理函数,时区转换成s
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//   YanDengxue     2010-09-09 18:00           Create
//--------------------------------------------------------------------------------
int newTimeZoneCal(DNP30 *dp)
{
    dp->time_zone_total_second = dp->time_zone_hour * 3600 + dp->time_zone_minute * 60;
    return NORMAL_SUCCESS;
}


// ------------------------new阶段调用函数(LinkSignalInWithPtr必须在New阶段完成)----------------------
// 动作报告
int newLinkInPtrTripVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->trip_refer_table==NULL) return -1;
    if(dp->trip_refer_table->num==0) return 0;
    
    dp->p_trip_value = (SIGNAL_VALUE**)calloc(dp->trip_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_trip_value==NULL)
    {
        DNP_DEBUG("DNP30:p_trip_value calloc failed!\n");
        return -1;
    }
    
    for(i=0;i<dp->trip_refer_table->num;i++) 
    {
        // DNP_DEBUG("trip refer item [%s]", dp->trip_refer_table->item[i]);
        if(getSignalName(dp->trip_refer_table->item[i],name)<0) return -1;
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_trip_value+i),name);
    }
    return 0;
}

// 自检报告
int newLinkInPtrSelfsupervVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->selfsuperv_refer_table==NULL) return -1;
    if(dp->selfsuperv_refer_table->num==0) return 0;
    
    dp->p_selfsuperv_value = (SIGNAL_VALUE**)calloc(dp->selfsuperv_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_selfsuperv_value==NULL)
    {
        DNP_DEBUG("DNP30:p_selfsuperv_value calloc failed!\n");
        return -1;
    }

    for(i=0;i<dp->selfsuperv_refer_table->num;i++) 
    {
        // DNP_DEBUG("selfsuperv refer item [%s]", dp->selfsuperv_refer_table->item[i]);
        if(getSignalName(dp->selfsuperv_refer_table->item[i],name)<0) return -1;
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_selfsuperv_value+i),name);
    }

    return 0;
}

// 变位报告
int newLinkInPtrBinchgVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->binchg_refer_table==NULL) return -1;
    if(dp->binchg_refer_table->num==0) return 0;
    
    dp->p_binchg_value = (SIGNAL_VALUE**)calloc(dp->binchg_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_binchg_value==NULL)
    {
        DNP_DEBUG("DNP30:p_binchg_value calloc failed!\n");
        return -1;
    }

    for(i=0;i<dp->binchg_refer_table->num;i++) 
    {
        // DNP_DEBUG("binchg item [%s]", dp->binchg_refer_table->item[i]);
        if(getSignalName(dp->binchg_refer_table->item[i],name)<0) return -1;
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_binchg_value+i),name);
    }

    return 0;
}

// 遥测
int newLinkInPtrTelemeterVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    //参数
    if(dp->telemeter_refer_table==NULL) return -1;
    if(dp->telemeter_refer_table->num==0) return 0;
    
    dp->p_telemeter_value = (SIGNAL_VALUE**)calloc(dp->telemeter_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_telemeter_value==NULL)
    {
        DNP_DEBUG("DNP30:p_telemeter_value calloc NULL!\n");
        return -1;
    }
    
    for(i=0;i<dp->telemeter_refer_table->num;i++)
    {
        // DNP_DEBUG("<< telemeter_refer_table->item[%d] ->num =%d = %s >>", i,dp->telemeter_refer_table->num, dp->telemeter_refer_table->item[i]);
        if(getSignalName(dp->telemeter_refer_table->item[i],name)<0)
        {
            DNP_DEBUG("item[%d]:%s get name failed", i, dp->telemeter_refer_table->item[i]);
            return -1;
        }
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_telemeter_value+i),name);
    }

    return 0;
}

// 模拟量
int newLinkInPtrAnalogVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->analog_refer_table==NULL) return -1;
    if(dp->analog_refer_table->num==0) return 0;

    dp->p_analog_value = (SIGNAL_VALUE**)calloc(dp->analog_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_analog_value==NULL)
    {
        DNP_DEBUG("DNP30:p_analog_value calloc failed!\n");
        return -1;
    }

    for(i=0;i<dp->analog_refer_table->num;i++) 
    {
        if(getSignalName(dp->analog_refer_table->item[i],name)<0)
        {
            DNP_DEBUG("item[%d]:%s get name failed", i, dp->analog_refer_table->item[i]);
            return -1;
        }
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_analog_value+i),name);
    }

    return 0;
}

// 故障信息
int newLinkInPtrFaultInfoVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->fault_info_refer_table==NULL) return -1;
    if(dp->fault_info_refer_table->num==0) return 0;

    dp->p_fault_info_value = (SIGNAL_VALUE**)calloc(dp->fault_info_refer_table->num,sizeof(SIGNAL_VALUE*));
    if(dp->p_fault_info_value==NULL)
    {
        DNP_DEBUG("DNP30:p_fault_info_value calloc failed!\n");
        return -1;
    }

    for(i=0;i<dp->fault_info_refer_table->num;i++) 
    {
        if(getSignalName(dp->fault_info_refer_table->item[i],name)<0)
        {
            DNP_DEBUG("item[%d]:%s get name failed", i, dp->fault_info_refer_table->item[i]);
            return -1;
        }
        linkSignalInWithPtr((Component *)dp,(void**)(dp->p_fault_info_value+i),name);
    }

    return 0;
}

// 遥控
int newLinkPtrTelectrlVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->telectrl_refer_table==NULL) return -1;
    if(dp->telectrl_refer_table->num==0) return 0;    

    dp->p_telectrl_logic2comm = (LOGIC2COMM *)calloc(dp->telectrl_refer_table->num,sizeof(LOGIC2COMM));
    if(dp->p_telectrl_logic2comm==NULL)
    {
        DNP_DEBUG("DNP30: p_telectrl_logic2comm calloc NULL!\n");
        return -1;
    }
    
    for(i=0;i<dp->telectrl_refer_table->num;i++) 
    {
        if(getSignalName(dp->telectrl_refer_table->item[i],name)<0) return -1;
        linkDigitalOrder(dp->p_telectrl_logic2comm+i,name,i,DNP_COMM_ID,NULL,NULL);
    }
    return 0;
}

// 出口
int newLinkPtrExportlVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];

    if(dp->export_refer_table==NULL) return -1;
    if(dp->export_refer_table->num==0) return 0;    

    dp->p_export_logic2comm = (LOGIC2COMM *)calloc(dp->export_refer_table->num,sizeof(LOGIC2COMM));
    if(dp->p_export_logic2comm==NULL)
    {
        DNP_DEBUG("DNP30: p_export_logic2comm calloc NULL!\n");
        return -1;
    }
    
    for(i=0;i<dp->export_refer_table->num;i++) 
    {
        if(getSignalName(dp->export_refer_table->item[i],name)<0) return -1;
        linkDigitalOrder(dp->p_export_logic2comm+i,name,i,DNP_COMM_ID,NULL,NULL);
    }
    return 0;
}

// 遥调
int newLinkInPtrTeleregulateVar(DNP30 *dp)
{
    int i;
    char name[NAME_STRING_LEN];
    char localBuffer[64] = {0};
    int localValue = 0;

    if(dp->teleregulate_refer_table==NULL) return -1;
    if(dp->teleregulate_refer_table->num==0) return 0; 

    #if 1
    dp->obj_sg_num = dp->teleregulate_refer_table->num;
    dp->obj_sg = (OBJ_SG *)calloc(dp->obj_sg_num, sizeof(OBJ_SG));

    for ( i = 0; i < dp->obj_sg_num; i++)
    {
        //获取信号名称
        if(getSignalName(dp->teleregulate_refer_table->item[i], name) < 0)
        {
            DNP_DEBUG("signal name is fail [name = %s]", dp->telemeter_refer_table->item[i]);
            return -1;
        }

        dp->obj_sg[i].dt = DT_FLOAT32;                         //设置数据类型
        dp->obj_sg[i].info = *getSettingInfoByName(name);      //获取定值信息
        dp->obj_sg[i].val = *getDeviceSettingValue(dp->obj_sg->info.grp, dp->obj_sg->info.section, dp->obj_sg->info.inf); 
    }

    for ( i = 0; i < dp->obj_sg_num; i++)
    {
        //获取属性
        if(getSignalAttribute(dp->teleregulate_refer_table->item[i], TYPE_REFER_INDEX1, localBuffer) < 0)
        {
            DNP_DEBUG("getSignalAttribute teleregulate_refer_table %s attr [%d] =%s error!",dp->teleregulate_refer_table->item[i], i, localBuffer);
            return -1;
        }

        if(sscanf(localBuffer, "%u", &localValue) < 0)
        {
            DNP_DEBUG("sscanf teleregulate_refer_table[%d]=%s error!", i, localBuffer);
            return -1;
        }
        else
        {
            DNP_DEBUG("localValue = %d \n", localValue);
            dp->obj_sg[i].gin = localValue;
        }
    }
    #endif
    
    #if 0
    dp->p_teleregulate_logic2comm = (LOGIC2COMM *)calloc(dp->teleregulate_refer_table->num,sizeof(LOGIC2COMM));
    if(dp->p_teleregulate_logic2comm==NULL)
    {
        DNP_DEBUG("DNP30: p_teleregulate_logic2comm calloc NULL!\n");
        return -1;
    }
    
    for(i=0;i<dp->teleregulate_refer_table->num;i++) 
    {
        if(getSignalName(dp->teleregulate_refer_table->item[i],name)<0) return -1;
        //linkAnalogOrder(dp->p_teleregulate_logic2comm+i,name,i,DNP_COMM_ID,NULL,NULL);
    }
    #endif

    return 0;
}

// SRAM
int newSramFileCreate(DNP30 *dp)
{
    (void)dp;
    
    int sram_flag;

    sram_flag = sramFileCreate("Dnp30Trip.add",sizeof(Uint16)*COMM_CONNECT_MAX);     // 给每个连接分配一个
    if(sram_flag==-1)
    {
        TRACE_EXCEPTION_DNP30("sramFileCreate failed!");
        return -1;
    }

    sram_flag = sramFileCreate("Dnp30Self.add",sizeof(Uint16)*COMM_CONNECT_MAX);
    if(sram_flag==-1)
    {
        TRACE_EXCEPTION_DNP30("sramFileCreate failed!");
        return -1;
    }

    sram_flag = sramFileCreate("Dnp30Bin.add",sizeof(Uint16)*COMM_CONNECT_MAX);
    if(sram_flag==-1)
    {
        TRACE_EXCEPTION_DNP30("sramFileCreate failed!");
        return -1;
    }

    return 0;
}

// ------------------------init阶段调用函数----------------------

int initSramFileGetContent(DNP30 *dp)
{
    sram_dnp_trip_addr = (Uint16 *)sramFileGetContent("Dnp30Trip.add");
    if(sram_dnp_trip_addr==NULL) return -1;
   
    sram_dnp_selfsuperv_addr = (Uint16 *)sramFileGetContent("Dnp30Self.add");
    if(sram_dnp_selfsuperv_addr==NULL) return -1;

    sram_dnp_binchg_addr = (Uint16 *)sramFileGetContent("Dnp30Bin.add");
    if(sram_dnp_binchg_addr==NULL) return -1;

    
    dp->p_sram_trip_file = (EVENT_FILE *)sramFileGetContent("evtTrip.rpt");
    if(dp->p_sram_trip_file==NULL)
    {
        DNP_DEBUG("ERROR:DNP Component Event dp->p_sram_trip_file is NULL!\n");
        return -1;
    }
    
    dp->p_sram_selfsuperv_file = (EVENT_FILE *)sramFileGetContent("evtSelf.rpt");

    if(dp->p_sram_selfsuperv_file==NULL)
    {
        DNP_DEBUG("ERROR:DNP Component Event dp->p_sram_selfsuperv_file is NULL!\n");
        return -1;
    }
    
    dp->p_sram_binchg_file = (EVENT_FILE *)sramFileGetContent("evtBin.rpt");
    if(dp->p_sram_binchg_file==NULL)
    {
        DNP_DEBUG("ERROR:DNP Component Event dp->p_sram_binchg_file is NULL!\n");
        return -1;
    }
    
    dp->p_test_telemeter_value = (float *)sramFileGetContent("televalue.f");
    if(dp->p_test_telemeter_value==NULL)
    {
        PRINT_ERR_IEC103("dp->p_test_telemeter_value is NULL!");
        return -1;
    }
    
    dp->p_test_telemeter_valid = (Uint8 *)sramFileGetContent("televalid.f");
    if(dp->p_test_telemeter_valid==NULL)
    {
        DNP_DEBUG("DNP30:dp->p_test_telemeter_valid is NULL!\n");
        return -1;
    }
    
    return 0;
}

//--------------------------------------------------------------------------------
//   Function: signalDescCopy
//      Input: DNP30 *dp
//     Output: DNP30 *dp
//     Return: int : 函数执行情况
//Description: 
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//   YanDengxue     2010-12-21 18:00   初始化时去除fault_info的无效条目
//--------------------------------------------------------------------------------
int signalDescCopy(DNP30 *dp)
{
    if(copySignalDecs(dp->trip_description,dp->trip_refer_table)<0) return -1;
    if(copySignalDecs(dp->selfsuperv_description,dp->selfsuperv_refer_table)<0) return -1;
    if(copySignalDecs(dp->binchg_description,dp->binchg_refer_table)<0) return -1;    
    if(copySignalDecs(dp->telemeter_description,dp->telemeter_refer_table)<0) return -1;
    if(copySignalDecs(dp->analog_description,dp->analog_refer_table)<0) return -1;
    if(copySignalDecs(dp->fault_info_description,dp->fault_info_refer_table)<0) return -1;
    if(copySignalDecs(dp->telectrl_description,dp->telectrl_refer_table)<0) return -1;
    if(copySignalDecs(dp->export_description,dp->export_refer_table)<0) return -1;      //新增
    if(copySignalDecs(dp->teleregulate_description,dp->teleregulate_refer_table)<0) return -1;

    return 0;
}

int initIec103Desc(DNP30 *dp)
{
    DEVICEDESC *p_device_desc;
    
    // 装置描述
    p_device_desc = getDeviceDesc();
    if(p_device_desc==NULL)
    {
        DNP_DEBUG("DNP30 getDeviceDesc NULL\n");
        return -1;
    }
    copyGlbDeviceDesc(&(dp->sys_to_app),p_device_desc);
    
    // 定值
    dp->sys_to_app.p_settinggrps = getDeviceSettingGrpInfo();
    if(dp->sys_to_app.p_settinggrps==NULL)
    {
        DNP_DEBUG("DNP30 getDeviceSettingGrpInfo NULL\n");
        return -1;
    }
    // 跳闸引用表
    if(dp->trip_refer_table->num)
    {
        dp->trip_description = (DESCRIPTION **)calloc(dp->trip_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->trip_description==NULL) return -1;
    }

    // 自检引用表
    if(dp->selfsuperv_refer_table->num)
    {
        dp->selfsuperv_description = (DESCRIPTION **)calloc(dp->selfsuperv_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->selfsuperv_description==NULL) return -1;
    }

    // 变位引用表
    if(dp->binchg_refer_table->num)
    {
        dp->binchg_description = (DESCRIPTION **)calloc(dp->binchg_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->binchg_description==NULL) return -1;
    }

    // 遥测引用表
    if(dp->telemeter_refer_table->num)
    {
        dp->telemeter_description = (DESCRIPTION **)calloc(dp->telemeter_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->telemeter_description==NULL) return -1;
    }

    // 模拟量引用表
    if(dp->analog_refer_table->num)
    {
        dp->analog_description = (DESCRIPTION **)calloc(dp->analog_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->analog_description==NULL) return -1;
    }
    
    // 故障信息引用表
    if(dp->fault_info_refer_table->num)
    {
        dp->fault_info_description = (DESCRIPTION **)calloc(dp->fault_info_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->fault_info_description==NULL) return -1;
    }

    // 遥控引用表
    if(dp->telectrl_refer_table->num)
    {
        dp->telectrl_description = (DESCRIPTION **)calloc(dp->telectrl_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->telectrl_description==NULL) return -1;
    }
    //出口引用表
    if(dp->telectrl_refer_table->num)
    {
        dp->export_description = (DESCRIPTION **)calloc(dp->export_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->export_description==NULL) return -1;
    }

    // 遥调引用表
    if(dp->teleregulate_refer_table->num)
    {
        dp->teleregulate_description = (DESCRIPTION **)calloc(dp->teleregulate_refer_table->num,sizeof(DESCRIPTION *));
        if(dp->teleregulate_description==NULL) return -1;
    }

    if(signalDescCopy(dp)<0) return -1;
    
    return 0;
}

int DNP30_ctrl_bs_callback(DNP30 *dp)
{
    DNP_DEBUG("DNP30_ctrl_bs_callback bs_mode[%u]", dp->ctrl_bs_mode);
    return 0;
}

int DNP30_SetDelayMeas(DNP30 *dp)
{
    // printf("SetDelayMeas >> val[%u] \n", dp->delayMeas);
}

int DNP3_set_pps_tick_avg(DNP30 *dp)
{
    // Uint32  pps_tick_avg = dp->dnp_pps_tics_avg;
    // printf("pps_tick_avg [%ld] \n", pps_tick_avg);
    // ioctl(htm1_fd, SET_TIME_SET_AVG, &pps_tick_avg);
    return 0;
}

int DNP30_set_ai_start_seq(DNP30 *dp)
{
    DNP_DEBUG("EXEC >> DNP30_set_ai_start_seq");
    int i,j;
    DNP *p_app_dnp;

    for ( i = 0; i < MAXCONSOLE/4; i++)
    {
        if(dp->dnp_ai_start_seq[i] != dp->dnp_ai_start_seq_last[i])
        {
            for ( j = 0; j < 4; j++)
            {
                /* code */
                p_app_dnp = &(app_dnp[i*4+j]);
                p_app_dnp->ai_start_seq = dp->dnp_ai_start_seq[i];
                DNP_DEBUG("[index = %d] AI begin seq[%u]",i*4+j, p_app_dnp->ai_start_seq);
            }
            dp->dnp_ai_start_seq_last[i] = dp->dnp_ai_start_seq[i];
        }
    }
    return 0;
}

int DNP30_set_di_start_seq(DNP30 *dp)
{
    DNP_DEBUG("EXEC >> DNP30_set_di_start_seq");
    int i,j;
    DNP *p_app_dnp;

    for ( i = 0; i < MAXCONSOLE/4; i++)
    {
        if(dp->dnp_di_start_seq[i] != dp->dnp_di_start_seq_last[i])
        {
            for ( j = 0; j < 4; j++)
            {
                /* code */
                p_app_dnp = &(app_dnp[i*4+j]);
                p_app_dnp->di_start_seq = dp->dnp_di_start_seq[i];
                DNP_DEBUG("[index = %d] DI begin seq[%u]",i*4+j, p_app_dnp->di_start_seq);
            }
            dp->dnp_di_start_seq_last[i] = dp->dnp_di_start_seq[i];
        }
    }
    return 0;
}

int DNP30_set_do_start_seq(DNP30 *dp)
{
    DNP_DEBUG("EXEC >> DNP30_set_do_start_seq");
    int i,j;
    DNP *p_app_dnp;

    for ( i = 0; i < MAXCONSOLE/4; i++)
    {
        if(dp->dnp_do_start_seq[i] != dp->dnp_do_start_seq_last[i])
        {
            for ( j = 0; j < 4; j++)
            {
                /* code */
                p_app_dnp = &(app_dnp[i*4+j]);
                p_app_dnp->do_start_seq = dp->dnp_do_start_seq[i];
                DNP_DEBUG("[index = %d] DO begin seq[%u]",i*4+j, p_app_dnp->do_start_seq);
            }
            dp->dnp_do_start_seq_last[i] = dp->dnp_do_start_seq[i];
        }
    }
    return 0;
}

int DNP30_set_master_link_addr(DNP30 *dp)
{
    DNP_DEBUG("EXEC >> DNP30_set_master_link_addr");
    int i,j;
    DNP *p_app_dnp;

    for ( i = 0; i < MAXCONSOLE/4; i++)
    {
        /* code */
        if (dp->dnp_master_link_addr[i] != dp->dnp_master_link_addr_last[i])
        {
            /* code */
            for ( j = 0; j < 4; j++)
            {
                /* code */
                p_app_dnp = &(app_dnp[i*4+j]);
                p_app_dnp->master_addr = dp->dnp_master_link_addr[i];
                DNP_DEBUG("[index = %d]master addr[%u]",i*4+j, p_app_dnp->master_addr);
            }
            dp->dnp_master_link_addr_last[i] = dp->dnp_master_link_addr[i];
        }
    }
    return 0;
}

int DNP30_set_slave_link_addr(DNP30 *dp)
{
    DNP_DEBUG("EXEC >> DNP30_set_slave_link_addr");
    int i,j;
    DNP *p_app_dnp;

    for ( i = 0; i < MAXCONSOLE/4; i++)
    {
        /* code */
        if (dp->dnp_slave_link_addr[i] != dp->dnp_slave_link_addr_last[i])
        {
            /* code */
            for ( j = 0; j < 4; j++)
            {
                /* code */
                p_app_dnp = &(app_dnp[i*4+j]);
                p_app_dnp->dnp_addr = dp->dnp_slave_link_addr[i];
                DNP_DEBUG("[index = %d]slave addr[%u]",i*4+j, p_app_dnp->dnp_addr);
            }
            dp->dnp_slave_link_addr_last[i] = dp->dnp_slave_link_addr[i];
        }
    }
    return 0;
}

