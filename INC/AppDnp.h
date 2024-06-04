
#ifndef _AppDnp_H
#define _AppDnp_H

#include "uapcslave.h"
#include "Dnp30Process.h"
// #include "Dnp30Map.h"
#include <pthread.h>
#include "adlist.h"
#include "dnp_sync.h"

//LPDU: Link Protocol Data Unit
//APDU: Application Protocol Data Unit
//APDU = APCI + ASDU
//APCI: Application Protocol Control Information
//ASDU: Application Service Data Unit
//DUI:  Data Unit Identifiers


#define     ENABLE_LOG                              (0)             /*日志使能*/
#define     USER_ZLOG                               (0)

#if (USER_ZLOG == 1)
#include <zlog.h>
extern zlog_category_t *c;
#endif

#define ENABLE_DEBUG        1
#define DNP_DEBUG(fmt, ...) do  { \
    if (ENABLE_DEBUG) printf("%s Line%d,%s "fmt"\r\n", __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
} while (0)

#define  ENABLE_NET_DBG     0
#define TRACE_NET(fmt, ...) do  { \
    if (ENABLE_NET_DBG) printf("%s Line%d,%s "fmt"\r\n", __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
} while (0)
                    

#define SENDDING_DATA 1//���ڷ�������
#define SEQ_AC_OF_SOE 0x10


#define DNP_APDU_LEN                  2048  //һ��������Ӧ�÷ֶεĳ���2K (AC[1]+AFUNC[1]+DATA[8192])
#define MAX_DNP_LINK_LAYER_LEN        292  //��·������ֽ���? [With CRC]//��·֡����ֽ���? 10+250+(250/16+1)*2=292
#define MAX_DNP_TRAN_LAYER_LEN        (MAX_DNP_LINK_LAYER_LEN - 10)//���������ֽ���282 [With CRC]    
#define MAX_DNP_CRC_LEN               (MAX_DNP_TRAN_LAYER_LEN / 18 + ((MAX_DNP_TRAN_LAYER_LEN % 18) ? 1 : 0) + 1) * 2//���CRC��34
#define MAX_DNP_LINK_LAYER_NO_CRC_LEN (DNP_APDU_LEN + 1 + 8)//��·������ֽ���?258 [WithOut CRC]
#define MAX_DNP_DATA_LEN              255 //length����󳤶�? [WithOut CRC]
#define MAX_DNP_TRAN_LAYER_NO_CRC_LEN 250 //�������󳤶� [WithOut CRC]
#define MAX_DNP_APP_LAYER_NO_CRC_LEN  249 //Ӧ�ò���󳤶�? [WithOut CRC]


//ͬ��ͷ�ֽ�(0x6405)
#define DNP_SYSNC1 0x05
#define DNP_SYSNC2 0x64

#define SECONDARY  0//PRM=0  
#define PRIMARY    1//PRM=1


#define B_DIR  0x80       
#define B_PRM  0x40
#define B_FCB  0x20
#define B_FCV  0x10
#define B_RES  0x20
#define B_DFC  0x10

/* 链路层功能码 */
#define FUNC_RESET_DL     0             // 复位链路      CON
#define FUNC_RESET_APP    1             // 复位用户进程  CON
#define FUNC_TST_DLST     2             // 测试链路      CON
#define FUNC_USER_DATA    3             // 请求用户数据(ACK)          CON
#define FUNC_UNACK_DATA   4             // 请求用户数据(NACK)   NACK
#define FUNC_REQ_DLKST    9             // 请求链路状态     ACK

//链路层响应功能码定义
#define FUNC_ACK                0       // ACK-�?认回�?
#define FUNC_NACK               1       // NACK-否定回答
#define FUNC_ACK_DLKST          0x0B    // 链路状态【DFC=0/1�?
#define FUNC_NOT_IMPLEMENTED    0x0F    // 未完成

//linkcontrol
#define DL_DIR(x)   (x & B_DIR)     /**< master->slave: 1 slave->master:0 */
#define DL_PRM(x)   (x & B_PRM)     
#define DL_FCB(x)   (x & B_FCB)
#define DL_FCV(x)   (x & B_FCV)
#define DL_DFC(x)   (x & B_DFC)
#define DL_FUNC(x)  (x & 0x0f)       
       
//transport layer
#define T_SEQ       0x3f      // trans layer sequence   bit    
#define T_FIR       0x40      // begin flag bit  
#define T_FIN       0x80      // end   flag bit 
#define TH_SEQ(x)  (x & T_SEQ)
#define TH_FIR(x)  (x & T_FIR)
#define TH_FIN(x)  (x & T_FIN)

//application layer
#define A_SEQ1    0x0f        // application layer response sequence  bit
#define A_SEQ2    0x1f        // unsolicited sequence bit
#define A_UNS     0x10        // unsolicited bit
#define A_CON     0x20        // control bit 
#define A_FIN     0x40        // end flag bit
#define A_FIR     0x80        // begin flag bit
#define APP_SEQ1(x) (x & A_SEQ1)
#define APP_SEQ2(x) (x & A_SEQ2) 
#define APP_SEQ(x)  (x & A_SEQ1) 
#define APP_CON(x)  (x & A_CON)
#define APP_FIN(x)  (x & A_FIN)
#define APP_FIR(x)  (x & A_FIR)
#define APP_UNS(x)  (x & A_UNS)

#define LST_OFFLINE     0 //��·����
#define LST_WAIT        1 //�ȴ��ط�
#define LST_ONLINE      2 //��·����
#define LST_BUSY        3 //��·æ


// application function
#define APP_CONFIRM_CODE                 0//报文�?认，无需回答
#define APP_READ_CODE                    1//从站送指定的数据对象，需应答
#define APP_WRITE_CODE                   2//�?
#define APP_SELECT_CODE                  3//选择
#define APP_OPERATE_CODE                 4//执�??
#define APP_DIRECT_OPERATE_CODE          5//ֱ直接控制
#define APP_DIRECT_OPERATE_NO_RESP_CODE  6//ֱ直接控制，无需回答
#define APP_FREEZE_CODE                  7//立即冻结
#define APP_FREEZE_NO_RESP_CODE          8//立即冻结-无需�?�?
#define APP_FREEZE_CLEAR_CODE            9//冻结并清�?
#define APP_FREEZE_CLEAR_NO_RESP_CODE    10//冻结并清�?-无需回答
#define APP_FREEZE_TIME_CODE             11//带时间冻�?
#define APP_FREEZE_TIME_NO_RESP_CODE     12//带时间冻�?-无需回答
#define APP_COLD_RESTART_CODE            13//冷启�?
#define APP_WARM_RESTART_CODE            14//�?�?�?
#define APP_INIT_DATA_CODE               15//数据恢�?�缺省�?
#define APP_INIT_APP_CODE                16//应用初�?�化
#define APP_START_APP_CODE               17//应用�?�?
#define APP_STOP_APP_CODE                18//应用停�??
#define APP_SAVE_CONFIG_CODE             19//保存配置
#define APP_ENABLE_UNSOLICITED_CODE      20                     /**< 使能非请响应 */
#define APP_DISABLE_UNSOLICITED_CODE     21//�?发报文�?��??
#define APP_ASSIGN_CLASS_CODE            22//类别分配
#define APP_DELAY_MEASUREMENT_CODE       23//时间延迟测量
#define APP_RECORD_CURRENT_TIME_CODE     24//

#define APP_RESPONSE_CODE                129//��Ӧ
#define APP_UNSOLICITED_CODE             130//������Ӧ

//IIN  bit  
#define IIN_L_ALLRTU      0x01          /**< Received a broadcast message. */
#define IIN_L_CLASS1      0x02          /**< Class1数据�?�? */
#define IIN_L_CLASS2      0x04          /**< Class2数据�?�? */
#define IIN_L_CLASS3      0x08          /**< Class3数据�?�? */
#define IIN_L_SETTIME     0x10          /**< 请求主站对时*/
#define IIN_L_NOACCESS    0x20          /**< 远方/就地  */       
#define IIN_L_ERROR       0x40          /**< 设�?�故�?*/
#define IIN_L_RESTART     0x80          /**< 设�?�重�?   */
#define IIN_H_OPFAIL      0x01          /**< 功能码未实现   */
#define IIN_H_UNKNOWN_OBJ 0x02          /**< 请求对象�?�?   */
#define IIN_H_UNKNOWN_Q   0x04          /**< 限定词或变程非法*/
#define IIN_H_OVERFLOW    0x08          /**< 事故或者缓冲区溢出*/
#define IIN_H_OPOK        0x10          /**< 所请求的操作已经执�?*/


#define AST_EMPTY   0  //Ӧ�ò㻺����Ϊ��
#define AST_READY   1  //Ӧ�ò㻺���������δ����?
#define AST_DOING   2  //Ӧ�ò㻺�������ڴ���
#define AST_DONE    3  //Ӧ�ò㻺�����Ѿ�����
#define AST_WAITACK 4  //Ӧ�ò㻺�����ȴ�ȷ��(ʼ�ղ�������Ӧ�÷ֶ�)


//******************************************************
//��ǰδ��������ݱ��?
//******************************************************
#define DNP_NO_DO_NEED_PROCESS      0xFF
#define DNP_FLAG_SOE                0x01
#define DNP_CURR_DO_PROCESSING         0
#define DNP_CURR_DO_PROCESS_FINISH    -1
#define DNP_DO_NEED_PROCESS_FLAG       1        /*< 需要执行�?�理标志 */
#define DNP_NO_DO_NEED_PROCESS_FLAG    0        /*< 不需要执行�?�理标志*/
#define DNP_SOE_CURR_FINISH           -1
#define DNP_SOE_CURR_UNFINISH          0

#define DNP_PRIMARY      1
#define DNP_SLAVE        0

//******************************************************
//��ǰ����Ҫ������?�������ĳ���
//******************************************************
#define MAX_DO_LEN  40 //һ������Ŀ�����󳤶ȣ�����Ӧ�ò���󲻳���?2048

#define MAX_DNP_REQ_DO_COPY      45 //�ṹ����dnp����Ķ���Ļ���,���ڵ���MAX_DNP_REQ_DO
#define MAX_APCONFIRM_CNT         3 //��ֵ����������Ŀ

//ʱ�����ó���


#define TIMER_MS                500                 
#define LIST_BUF_FRAME_NUM_MAX  10000               /*< ������Ӧ��������С  */
#define UNS_LIST_BUF_NUM  		5001                /*< ������Ӧ��������С(ͻ��)  */
#define GS_WRITE_NUM_MAX        512                 /*< һ��д��ֵ��������    */

#define DNP_TIME_DELAY_STABILE          5 // 对时误差补偿
#define DNP_COLD_RESTART_TIME_DELAY     5000 //


#define ATTR_TYPE_VSTR  1           //STR
#define ATTR_TYPE_UINT  2           //
#define ATTR_TYPE_INT  3
#define ATTR_TYPE_FLT  4
#define ATTR_TYPE_OSTR  5
#define ATTR_TYPE_BSTR  6
#define ATTR_TYPE_LIST  254
#define ATTR_TYPE_EXLIST  255

typedef struct
{
	unsigned char type;
	union
	{
		double f_value;
		char   s_value[100];	// ֧��15�����ִ洢
	}value;
}DEV_ARRT_VALUE;

//******************************************************
//ң��
//******************************************************
typedef struct 
{
    VALUE  set_write_value;
    DESCRIPTION set_write_info;
    Uint16 set_write_group;
    Uint16 set_write_index;
    Uint16 set_write_section;
} SET_WRITE_STR;

//���ݶ���ͱ���?
#define DNP_TELE_CTRL         0x0c01  // CROB
#define DNP_TELE_REGULATE01   0x2901  // 
#define DNP_TELE_REGULATE02   0x2902  // Analog output - 16bit
#define DNP_TELE_REGULATE03   0x2903  // ң��


typedef struct
{
    IN_VALUE recv_gid[2];          // 存放主站下发的遥控或遥调�?
    Uint16 write_num[2];           // ÿ�ν��յ�ң�ص�ĸ�����Ŀǰ��֧��?1��
    Uint16 write_node[2];          
    Uint32 dnp_index[2];           // ң�ص�Ż�������?
    Uint8 request_qualifier[2];    // 请求限定�?
    Uint8 control_code[2];         // ��D7,D6�жϷֺϲ���
    Uint8 count[2];
    Uint32 on_time[2];
    Uint32 off_time[2];
    Uint32 overtime_cnt;           // ִ��֮ǰ���ж������Ƿ�ʱ
    Uint8 in_progress;             // ����ͬһ��̨��ǰһ����δ���ʱ�����һ����
    Uint8 status;                  // ����յ���ң�ر��ĺ���״�?0���������յ���1������ʱ��2����ǰû�����䡰ѡ�񡱣�3�������ʽ����?4��������Ϊ�˵�֧��
    Uint8 extern_index;
    Uint8 app_size;                // һ��obj�Ĵ�С�����ڶ��obj��ʱ��ǰ��

    Uint16 bs_overtime_cnt;        /**< Remote lock counter   */
    Uint16 remote_ctrl_index;      /**< Records the last remote control index*/
    Uint8  ucHaveControl;          /**< 遥控控制权，在选择成功后，或者控制权，遥控取消，或者遥控超时，取消控制权，如果遥控成功，则在一个固定延时后取消控制权*/
    Uint16 usKeepAliveControl;     /**< 遥控控制权活动时间 */
} DNP_TELE_CHECK_STR;

//���պ�̨ң�ض���
typedef struct
{
    Uint8 control_code;//��D7,D6�жϷֺϲ�����
    Uint8 count;
    Uint32 on_time;
    Uint32 off_time;
    Uint8 status;
} DNP_CTRL_DO;    

//*******************************************************
//���Ĵ����ṹ
//******************************************************

//��1970��1��1��0MS��ʼ��6�ֽھ���MSʱ��
typedef struct
{
    Uint8 ms[6];
}DNP_TIME;


typedef struct
{
    union
    {
        unsigned char data[MAX_DNP_DATA_LEN];
        struct
        {
            unsigned char link_control;
            unsigned char dest_addr_l;
            unsigned char dest_addr_h;
            unsigned char src_addr_l;
            unsigned char src_addr_h;
            unsigned char th;
            unsigned char ac;
            unsigned char fc;
            unsigned char data_object[MAX_DNP_APP_LAYER_NO_CRC_LEN - 2];
        }struct_data;
    }rcv_data;
    unsigned char length;
}DNP_RCV_DATA;


typedef union
{
    unsigned char data[DNP_APDU_LEN];
    struct
    {
        unsigned char ac;           /**< 应用层控制域 */
        unsigned char fc;           /**<  */
        unsigned char iin_l;
        unsigned char iin_h;
        unsigned char data_object[DNP_APDU_LEN - 4];
    }send_data;
}DNP_SEND_DATA;

typedef struct
{
    Uint16 do_index;                        /**< 变程起�?�位�? */
    Uint16 range_stop;                      /**< 变程结束位置 */
    Uint8  request_qualifier;               /**< 请求限定�? */
    Uint8  response_qualifier;              /**< 响应限定�? */
    Uint8  response_obj_header_lenth;       /**< 对象(对象�?1bit+变体1bit+限定�?1bit)+变程长度 */
    Uint8  real_priority;                   /**< 优先�? */
    Uint8  request_flag;                    /**< 请求标志 */
    Uint8  end_flag;
    Uint8  class;
}DNP_REQ_DO;


typedef struct
{
    Uint8 class;
}BI_RELATED;

typedef struct
{
    float old_value;
    Uint8 in_buffer;
    Uint8 class;
    float deadband;
}AI_MAP_RELATED;

 #define MAX_FD103_BUF_LEN       (16*1024)
 

typedef struct 
{
    Uint8  active;
    int port; 
    Uint16 dnp_addr;                       
    Uint16 dnp_addr_old;                   

    int     fd;
    Uint8 send_reset_flag;
    Uint8 send_fcb_flag;

    Uint16  tcp_timeout;
    
    Uint32  disable_link_lay_ack;           
    Uint32  disable_uns_ack;                
    Uint32  disable_cold_restart;           
    Uint32  disable_analog_output;          

    Uint32  master_ip;
    Uint32 master_ip_old;
    Uint16 master_addr;
    Uint16 master_addr_old;
    Uint8 session_en;
    Uint8 session_en_old;
    Uint8  map_index;
    Uint8  map_old;
    Uint8   def_class_bi;          // Class For Binary Event Data
    Uint8   def_class_ai;          // Class For Analog Event Data
    Uint16  timerq;           // Minutes For Request Interval
    Uint8   stimeo;           // Seconds to select/Operate Time_out
    Uint8   unsol_en;         // Enable Unsolicited Reporting
    Uint8   unsol_en_old;         // Enable Unsolicited Reporting
    Uint8  unsol_retry;       // Unsolicited Message Before Offline Retry
    // Uint8 unsol_timeout;      // Unsolicited Message Time-Out before Offline
    Uint16 unsol_offl_tout;   // Unsolicited Message Offline Time-Out
    Uint32 obj1_def_var;       // Object 1, default variation
    Uint32 obj2_def_var;       // Object 2, default variation
    Uint32 obj10_def_var;      // Object 10, default variation
    Uint32 obj20_def_var;      // Object 20, default variation
    Uint32 obj22_def_var;      // Object 22, default variation
    Uint32 obj30_def_var;      // Object 30, default variation
    Uint32 obj32_def_var;      // Object 32, default variation
    Uint32 obj40_def_var;      // Object 40, default variation
    Uint32 obj52_def_var;      // Object 52, default variation

    Uint8  al_timeout;       // App link time-out, seconds;hidden if dretry set to 0
    // Uint8  dl_confirm;        // Data link confirm
    Uint8  dl_retry;          // Data link retries
    Uint8  dl_timeout;       // Data link time-out, seconds;hidden if dretry set to 0
    Uint8 self_addr_en;      // Self Address Enable
    Uint32 time_synch_interval;              
    Uint8 dnp_request_timesyn_flag;     /**< 对时请求标志 */       
    Uint8 dnp_request_timesyn_cnt;      
    Uint8 dnp_recieve_timesyn_flag;          
    Uint32 timesyn_interval_cnt;             
    Uint32 time_synch_interval_old;
    Uint8 select_operate_timeout;            
    
    Uint8 en_class1_unsol;         
    Uint8 en_class2_unsol;          
    Uint8 en_class3_unsol;          
    
    Uint16 class1_num;              
    Uint16 class2_num;              
    Uint16 class3_num;              
    Uint16 bi_chg_num;
    Uint16 ai_chg_num;
    Uint16 buf_num;
    Uint16 buf_size;
    Uint8 buffer_overflow;
    int class_in_buf[3];
    
    Uint8 print_app_info_cnt;
    Uint8 print_app_info_cnt_old;
    
    Uint16 print_rpt;           //打印数据接收报告标志
    
    Uint8 cfg_error;
    
    Uint8 event_rpt_cleared;
    Uint8 dnp_cold_restart_flag;             
        
    Uint8 *p_bi_class;
    AI_MAP_RELATED *p_ai_map_rel;
    
    struct LBC* event_list_buf;

    struct LBC* sol_present_list_buf;           //挂起的SOE列表
       
    Uint8  unsol_retry_cnt; 
    
    int     socket_pipe[2];
    
    Uint8  dnp_device_restart_flag;             /**< 装置重启标志 */
    Uint8  dnp_fcb_last;                        /**< 记录FCB */
    Uint8  dnp_receive_first_fcv_flag; 
    Uint8  dnp_receive_first_app_flag;
    Uint8  dnp_receive_rest_link_flag;          /**< 复位链路完成标志 */
    Uint8  dnp_broadcast_frame_flag;            /**< 广播地址标志 */                     
    Uint8  rec_broadcast_flag;                  /**< Broadcast flag bit */
    
    Uint8  dnp_first_app_frame_flag;            /**< 应用层第一帧标志 【0: 第一帧 1: 不是第一帧】 */
    Uint8  dnp_request_apconfirm_flag;          /**< 应用层请求确认标志 */
    Uint8  dnp_receive_apconfirm_flag;
    Uint8  al_overtime_cnt; 
    Uint8  dl_overtime_cnt; 
    Uint8  dl_retry_cnt; 
	Uint8  link_status_req_flag;
    
    Uint8  dnp_seq_unsol_last;                  /**< 突发消息的应用层序列号 */
    Uint8  dnp_seq_sol_last;
    Uint8  cur_seq;                             /**< 收到的应用层序列号 */
    Uint8  dnp_th_seq_last;                     /**< 传输层序列号 */
    
    Uint32 dnp_soe_do_flag;
    Uint8  dnp_app_resend_flag;
    Uint8  dnp_processing_change_event;
    
    struct timeval record_time_val;  
    Uint8 record_time_flag;

    Uint16 snd_len,ap_len,ap_cur_len;
    Uint16 saved_snd_len,saved_ap_len,saved_ap_cur_len;
    Uint8  link_control;
    
    SET_WRITE_STR  set_write_str[16];
    Uint16 set_write_num;
    Uint16 *p_sram_dnp_trip_addr;
    Uint16 *p_sram_dnp_selfsuperv_addr;
    Uint16 *p_sram_dnp_binchg_addr;
    Uint16 *p_sram_dnp_nof_addr;
    
    DNP_TELE_CHECK_STR telectrl_check;    
    DNP_TELE_CHECK_STR teleregulate_check;
    DNP_TELE_CHECK_STR tele_check_bak;    

    Uint8 last_sel_sq;

    struct timeval dnp_enter_main_process_time;                            

    struct LBC* l1_list_buf;               
    pthread_mutex_t l1_mutex;
    pthread_mutex_t msg_send_mutex;
		   
    Uint8  dnp_cur_process_do_index;
    Uint16 dnp_cur_do_less_priority;

    DNP_REQ_DO dnp_req_do_stack[MAX_DNP_REQ_DO_COPY];
    
    int     timer_pipe[2];

    Uint32 sol_overtime_cnt;
    Uint16 unsol_overtime_cnt;
    Uint8 cur_state;
    int     has_deferred_req;   //延迟请求
    DNP_RCV_DATA dnp_deferred_rcv_data;    
    UNS_ITEM uns_item;
    Uint8 rec_init_null_uns_con;

	DNP_RCV_DATA dnp_rcv_data;
    DNP_SEND_DATA dnp_send_data;   
    Uint8 dnp_send_data_bk[300];    /**发送的消息备份 */
    Uint8 dnp_send_data_len_bk;     /**<发送的消息长度 */
	
	Uint8 class_flag[3];
    
    unsigned char last_data_object[MAX_DNP_APP_LAYER_NO_CRC_LEN - 2];

    //CLAY
    list    *bs_remote_ctrl_list;        
    Uint32  ai_start_seq;
    Uint32  di_start_seq;
    Uint32  do_start_seq;
    Uint16  last_dnp_selfsuperv_addr;           
    Uint16  last_dnp_binchg_addr;               
    Uint16  last_dnp_trip_addr;                 
    Uint16  console_index;                 
    // list    *suspend_sync_soe_list;             /**< 来自主机的�??挂起的同�?soe */
    // list    *confirm_sync_soe_list;             /**< 来自主机的�??�?认的同�??soe */
    SOE_Vector_t suspend_SOE_Vector;
    SOE_Vector_t confirm_SOE_Vector;
    Uint32  last_receive_timeval;               //上次接收到的主站时间
    Uint32  sync_diff;                          //两次对时的间隔差值
    Uint32  conn_seq;                           /*连接序号*/
}DNP;

typedef struct
{
    Uint16 data_object;//DNP֧对象
    Uint8  priority;//优先�?
    int (*function)(DNP *dnp); //处理函数
}DNP_SUPPORT_DO;

typedef struct 
{
    struct LBNODE* node;
    Uint8 type;
} PRESEND_ITEM;


//====================================================================
//�ⲿ�ӿڱ���
//====================================================================
extern DNP app_dnp[];  
extern DNP_SUPPORT_DO dnp_support_do[];

//====================================================================
//DNP���غ�������
//��������˳�򼴺������ļ��е�˳��
//====================================================================
extern int  sendDataMakePacket(DNP *dnp, unsigned char *fv_p_send_data, unsigned char *dnp_send_data);
extern int  sendDnpData(DNP *dnp, unsigned char const *fv_p_send_data, Uint8 fv_app_code);
extern int  sendMinLengthDnpFrame(DNP *dnp, unsigned char fv_link_control);
extern int  processDnpLinkLayerData(DNP *dnp);
extern int  processDnpTrLayerData(DNP *dnp);
extern int  processDnpAppLayerData(DNP *dnp);
extern int  dnpProcess(DNP *dnp);//dnp������
extern int  dnpResetFlag(DNP *dnp);
extern int  dnpClearBuf(DNP *dnp);

extern int  processDnpDelayMeasure(DNP *dnp);
extern int  processDnpWrite(DNP *dnp);
extern int  processDnpConfirm(DNP *dnp);
extern int  processDnpRead(DNP *dnp);

extern int processDnpSelect(DNP *dnp);
extern int processDnpOperate(DNP *dnp);
extern int processDnpDirectOperate(DNP *dnp);
extern int processDnpDirectOperateNoRe(DNP *dnp);
extern int processDnpColdRestart(DNP *dnp);
extern int processDnpStart(DNP *dnp);
extern int processDnpStop(DNP *dnp);
extern int processDnpUnsolicited(DNP *dnp);
extern int processDnpAssignClass(DNP *dnp);



extern int dnpCtrlFormatCheck(DNP *dnp,Uint8 index);
extern int dnpTelectrlRecvFromLogic(LOGIC2COMM *logic2comm);
extern int dnpTeleregulateRecvFromLogic(LOGIC2COMM *logic2comm);

extern int processAllObjects(DNP *dnp);
extern int  dnpGetFun(DNP *dnp);
extern int  dnpCurrProcessDoOutStack(DNP *dnp);
extern int  dnpProcessDoObjHeader(DNP *dnp, Uint16 fv_start_offset, Uint16 fv_range_start, Uint16 fv_do_num);

extern int  processClassEvent(DNP *dnp);
extern int  processAllObject(DNP *dnp);
extern int  processBinInObject(DNP *dnp);
extern int  processBinOutObject(DNP *dnp);

//clay add
extern int  processCounterObject(DNP *dnp);
extern int  processFrozenCounterObject(DNP *dnp);
extern int  processCounterEventObject(DNP *dnp);


extern int  processAnaInObject(DNP *dnp);
extern int  processAnaDeadbandObject(DNP *dnp);
extern int processWriteDeadband(DNP *dnp);
extern int  processAnaChgObject(DNP *dnp);
extern int  processAnaOutObject(DNP *dnp);
extern int  processBinChgObject(DNP *dnp);
extern int  processTimeObject(DNP *dnp);

extern int  processClassOne(DNP *dnp);
extern int  processClassTwo(DNP *dnp);
extern int  processClassThree(DNP *dnp);
extern int  processClassZero(DNP *dnp);
extern int processIinObject(DNP *dnp);


extern int genrtDnpRptSpon(DNP *dnp, struct LBC* lbcp);

extern int  processWriteIin(DNP *dnp);
extern int  processWriteTime(DNP *dnp);
extern int  processCtoTime(DNP *dnp, const Uint16 fv_start_offset, const struct timeval first_time_val);
extern int processWriteRecordTime(DNP *dnp);
extern int processDnpRecordTime(DNP *dnp);

extern DNP_TIME dnpTimevalToMsTimeCal(struct timeval fv_timeval);
extern struct timeval dnpMsTimeToTimevalCal(DNP_TIME dnp_time);

extern int32 dnpAnaValToInt(IN_VALUE * p_in_value, DESCRIPTION *p_signal_desc);
extern float dnpAnaValToIntWithPoint(IN_VALUE * p_in_value, DESCRIPTION *p_signal_desc);
extern float dnpSetValToIntWithPoint(double *p_local_double_value, DESCRIPTION *p_signal_desc);

// extern int16 dnpIndexToIec103Index(Uint16 dnp_index, REFPARAMETER *p_refer_table, Uint8 *p_ctrl_value);
// extern Uint16 dnpIec103IndexToIndex(Uint16 iec103_index, Uint8 *p_ctrl_value);
// extern int16 dnpSetIndexToIec103Index(Uint16 dnp_index, Uint8 *p_ctrl_value);
// extern int16 dnpVlinkIndexToIec103Index(Uint16 dnp_index, Uint8 *p_ctrl_value);

extern int dnpCrcCheckAndErase(unsigned char *fv_p_dst, const unsigned char *fv_p_src);
unsigned short crcCal(const unsigned char *fv_ptr, unsigned char fv_length);

extern int dnpSendAppData(DNP *dnp, Uint8 fv_app_code);
extern int delConfirmedNode(DNP *dnp);
extern int resetPresendNode(DNP *dnp);

/*add by clay*/
/**
 * @brief   同步事件到控制台
 */
extern int dnpSyncEventToConsole(DNP *dp);

extern int dnpProcess(DNP *dnp);
extern int HandleTimeTask(DNP *dnp);
extern int getOneUns(DNP *dnp,UNS_ITEM *p_uns_item);
extern int initMapRelatedVar(DNP *dnp);
extern int clearSolBuf(DNP *dnp);
//====================================================================
//�ⲿ�ӿں���
//====================================================================
// extern int IgnoreClass0SOE(DNP *dnp);
extern int printAppCommInfo(DNP *dnp);
extern int verifyMap(DNP *dnp);

extern int sys_my_max(int *data, int num);
extern int dnpDelEventBuf(DNP *dnp);
extern int sendInitUnsResponse(DNP *dnp);
extern int sendResetLinkRpt(DNP *dnp);

extern const Uint8 Obj1DefVarTable[];
extern const Uint8 Obj2DefVarTable[];
extern const Uint8 Obj10DefVarTable[];
extern const Uint8 Obj20DefVarTable[];
extern const Uint8 Obj22DefVarTable[];
extern const Uint8 Obj30DefVarTable[];
extern const Uint8 Obj32DefVarTable[];
extern const Uint8 Obj40DefVarTable[];

#endif
