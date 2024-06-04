#ifndef _Dnp30_H
#define _Dnp30_H

#include <pthread.h>

#include "HMISub.h"
#include "AppDnp.h"
#include "Hmicommon.h"
#include "EventExtern.h"
#include "WaveExtern.h"
#include "PrintExtern.h"
#include "threadpool.h"
// #include "typedef.h"
#include "TypeDefine.h"
#include "adlist.h"

#define SET_TIME_SET_AVG        (_IO(41, 'h'))


#define COMM_PORT_NUM              2                        // 通讯口个数
#define MAXCONSOLE                 16
#define COMM_CONNECT_MAX          (COMM_PORT_NUM+MAXCONSOLE)
#define EXTERN_CMD_NUM             10


#define MSG_TIME_TASK 1
#define MSG_CLOSE_SOCKET 2

#define TYPE_REFER_INDEX0 0
#define TYPE_REFER_INDEX1 1
#define TYPE_REFER_INDEX2 2
#define TYPE_REFER_INDEX3 3
#define TYPE_REFER_INDEX4 4

#define MASTER_MODE 1
#define SLAVE_MODE 0        


#define ENABLE_SHARED_EVENT_BUFF                1               /*共享事件缓存标志*/

/*主站连接模式*/
#define  FORWARD_ALL_MASTER_CONN                 0              /*转发全部连接的主站*/
#define  FORWARD_LAST_MASTER_CONN                1              /*转发最后一个连接的主站*/



/*共享事件缓存*/
struct sShared_EVbuff {
    Uint16  trip_ev_addr;                       /*跳闸事件地址*/
    Uint16  selfcheck_ev_addr;                  /*自检事件地址*/
    Uint16  binchg_ev_addr;                     /*变位事件地址*/                      
    struct LBC* ev_list;                        /*事件链表*/
};


//DNP30结构
typedef struct 
{
    #include "BaseComponent.h"
	
    // 输入变量
    Uint8 *p_opt_moniblk_input;              // 24V投检修态开入
    Uint8 *p_comm_test_enable;
    Uint8 *p_extern_set_time_enable;         /*< 对时允许使能   */
    Uint8   std_time_src;                      /*< 对时模式   */
    Uint16  delayMeas;                      /**< 延迟测量 */
    Uint32  dnp_pps_tics_avg;               /**< PPS平均计数 */     
    Uint16  sync_time_compensate;           //对时误差补偿
    

    Uint8 *p_event_rpt_cleared;
    Uint8 *p_event_wave_syn;
    
    Uint8 *p_remote_control_input;           // 控制软压板、切区、定值
    Uint8 *p_dsp_ykyt_input;                 // 遥控、遥调投入允许
    int8  time_zone_hour;
    int8  time_zone_minute;
    
    // 输出变量
    Uint32 timer_beat;					     // 进程监视,心跳计数器
    Uint8 extern_cmd[EXTERN_CMD_NUM];        // 扩展输出   
    Uint16 set_time_count;                   // 每对时一次，则该值+1
    Uint32 to_dsp_bs_timeout;                //输出到DSP遥控闭锁时间
    int16  to_dsp_do_val;                    /**< 遥控闭锁值 */
    Uint16 real_delay_meas;                  /**< 实际延迟测量值 */ 

        
    // 参数
    char component_args[NAME_STRING_LEN];

    Uint8 remote_modify_set;                 // 远方修改定值
    Uint8 remote_control_vlink;              // 远方控制压板
    Uint8 remote_control_setno;              // 远方切区
    Uint8 *dev_mode;                          /**< device mode [1: master mode  0: slave mode]*/
    Uint8 last_dev_mode; 
    Uint8 dev_mode_changer;                  /**< 设备模式变化 */
    Uint16  ctrl_bs_timeout;                 /**< Remote control block timeout  set*/ 
    Uint32  ctrl_bs_mode;                    /**< Remote control block mode  [0: signal bs  1: global bs ]*/
    // Uint8   master_multi_conn_mode;          /**< 主站多连接数据转发模式 [0: 多连接全部转发  1: 多连接仅转发最新连接] */    
    Uint16  dnp_ai_start_seq[4];             /**< dnp主站遥测点表起始序号 */
    Uint16  dnp_ai_start_seq_last[4];             
    Uint16  dnp_di_start_seq[4];             /**< dnp主站遥信点表起始序号 */
    Uint16  dnp_di_start_seq_last[4];             
    Uint16  dnp_do_start_seq[4];             /**< dnp主站遥控点表起始序号 */
    Uint16  dnp_do_start_seq_last[4];       
    Uint16  dnp_master_link_addr[4];         /**< DNP主站链路层地址 */
    Uint16  dnp_master_link_addr_last[4];         
    Uint16  dnp_slave_link_addr[4];          /**< DNP从站链路层地址 */    
    Uint16  dnp_slave_link_addr_last[4];      
    
    Uint16 dnp_tcp_port_number;              // DNP端口号,20000
    Uint16 dnp_port[4];                      //对应4个主站
    Uint16 dnp_port_old[4];
    int dnp_listen_sock[4];                  //监听socket
    Uint32 multi_delay_time;                 // 传输层多帧报文之间传输延时；如果仅有一帧数据不延时；单位ms
    // Uint8 language_type;
    
    // 内部变量
    Uint8 init_start;
    Uint8 setting_modified_old;
    Uint8 setting_group_changed_old;
    Uint8 language_type_old;
    Uint8 telemeter_format_old;
    Uint16 dnp_tcp_port_number_old;          // DNP端口号,20000
    Uint16 udp_send_sock_no;
    Uint16 udp_recv_sock_no;
    int32 time_zone_total_second;
    Uint8 class_use_map_not_set;
    Uint8 event_wave_syn;
    Uint8 master_conn_mode;     /*主站连接模式 [0: 单连接  1: 多连接]*/
    Uint16 analogChgThreshold;  /*模拟量变化阈值，港灯需求*/

    // 模拟量
    REFPARAMETER* analog_title_refer_table;  // 中英文以':' 分隔,不同组标题以';'相隔
    DESCRIPTION** analog_description;
    REFPARAMETER* analog_refer_table;
    SIGNAL_VALUE** p_analog_value;
    
    // 故障信息
    DESCRIPTION** fault_info_description;
    REFPARAMETER* fault_info_refer_table;
    SIGNAL_VALUE** p_fault_info_value;

    // 遥测
    DESCRIPTION** telemeter_description;
    REFPARAMETER* telemeter_refer_table;
    SIGNAL_VALUE** p_telemeter_value;
    float *p_test_telemeter_value;
    Uint8 *p_test_telemeter_valid;           // 遥测置数有效

    // 遥控
    DESCRIPTION** telectrl_description;
    REFPARAMETER* telectrl_refer_table;
    LOGIC2COMM *p_telectrl_logic2comm;

    // 出口
    DESCRIPTION** export_description;
    REFPARAMETER* export_refer_table;
    LOGIC2COMM *p_export_logic2comm;

//    // 遥调
    DESCRIPTION** teleregulate_description;
    REFPARAMETER* teleregulate_refer_table;
    LOGIC2COMM *p_teleregulate_logic2comm;

    // 动作元件
    DESCRIPTION** trip_description;
    REFPARAMETER* trip_refer_table;
    SIGNAL_VALUE** p_trip_value;
    
    // 装置自检
    DESCRIPTION** selfsuperv_description;
    REFPARAMETER* selfsuperv_refer_table;
    SIGNAL_VALUE** p_selfsuperv_value;

    // 变位信息
    DESCRIPTION** binchg_description;
    REFPARAMETER* binchg_refer_table;
    SIGNAL_VALUE** p_binchg_value;

    // 各个报文SRAM文件指针
    EVENT_FILE *p_sram_trip_file;
    EVENT_FILE *p_sram_selfsuperv_file;
    EVENT_FILE *p_sram_binchg_file;
    // WAVE_FILE *p_sram_wave_file;
    
    SETTING remote_modify_set_info;
    SETTING remote_control_goose_info;
    SETTING remote_control_setno_info;
    SETTING macro_section_info;
    
    struct threadpool *p_thread_pool;

    MEM_SYS_TO_APP_STR sys_to_app;

    OBJ_SG        *obj_sg;          //遥调对象
    int  obj_sg_num;                //遥调对象个数
	
	char dnp_ver[32];

    // 元件公用缓存
    char component_buf[COMPONENT_BUF_SIZE];


    //clay
    list    *active_dnp_connection;             /**< 活动的DNP连接 */
    char    opposite_ip[16];                    /**< 对侧IP */
    Uint8   soe_sync_err;                       /**< SOE主备同步状态[1:同步错误 0:同步正常 ] */
    time_t  diff_time;                          /**< 主站下发的对时时间和系统当前时间差值 */
    Uint16  rd_pps_tick_avg_cnt;                /**< 读取/proc/shmbus文件 */
    Uint8   B_SYNC_;                            /**< 如果=1，则完成一次B码对时 */
    Uint8   WR_BACK_PPS;                        /**< 如果=0,将从B码学习的到的pps平均值写回到驱动 */
    Uint32  g_conn_seq;                         /*连接序号，每一次新的连接递增1*/
    Uint8   g_conn_num;                         /*连接数量*/
    
    // pthread_mutex_t unsolistic_lock;            /**< 突发上送互斥锁 */

    //FILE    *fp;
    //共享事件缓存区
// #if ENABLE_SHARED_EVENT_BUFF
//     struct sShared_EVbuff   shared_ev_buff;
// #endif

}DNP30;

//====================================================================
//外部接口变量
//====================================================================
extern DNP30 *pDnp30;



//====================================================================
//DNP本地函数声明
//函数声明顺序即函数在文件中的顺序
//====================================================================
extern int initDNP30Desc(DNP30 *dp);

extern void linkProcess(DNP30 *dp);
extern void timerTask(DNP30 *dp);




//====================================================================
//外部接口函数
//====================================================================
extern DNP30 *newDnp30(Component *Parent,const char *Name);
extern int initDnp30(DNP30 *dp);

#endif



