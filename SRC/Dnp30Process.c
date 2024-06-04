
/**********************************************************************
* FileName:                    Dnp30Process.c
*
* Hardware:                    NR1102
*
* Description:                 DNP报文处理模块，网口和串口公用
*
* Author:                      ZhouJin, Nari-Relays
*
* History:                     Created at 2014.05.23
*
* Version:                     1.0
*
* Rev History:
*       <Author>        <Data>        <Version>        <Description>
*       ZhouJin       2014/05/12       1.00             Created
**********************************************************************/

#include <math.h>

#include "fd103.h"
#include "listbuf.h"
#include "Dnp30.h"
#include "AppDnp.h"
#include "SockDnp.h"
#include "Dnp30Map.h"
#include "Dnp30Process.h"
#include "dnp_sync.h"
#include "log.h"
#include "dnputil.h"

int ProcessUnsolRpt(DNP *dnp);
int printUnsolList(DNP *dnp);
int genrtUnsRptFromList(DNP *dnp);
int resendDnpData(DNP *dnp);
int collisionDetection(struct UART *dp);

//--------------------------------------------------------------------
//   Function: dnpProcess
//   Input: struct UART *dp:
//   Output: void
//   Return: int: 程序执行结果
//   Description: 报文处理中断服务子程序
//   ModifyTime    Reason
//--------------------------------------------------------------------
int dnpProcess(DNP *dnp)
{
    struct timeval sys_timeval;

	//记录入口时系统时间值，用作时间校准,不能放在最前
    gettimeofday(&sys_timeval,NULL);
    dnp->dnp_enter_main_process_time.tv_sec = sys_timeval.tv_sec;
    dnp->dnp_enter_main_process_time.tv_usec = sys_timeval.tv_usec;

    // 广播报文（可能是应用层或者仅链路层），置bit0；仅链路层时，不回复报文，不置IIN1-0
    if( dnp->dnp_rcv_data.rcv_data.struct_data.dest_addr_h==0xFF )
    {
        if((dnp->dnp_rcv_data.rcv_data.struct_data.dest_addr_l==0xFF)
         ||(dnp->dnp_rcv_data.rcv_data.struct_data.dest_addr_l==0xFD))
            dnp->dnp_broadcast_frame_flag = 0x01;           //广播报文
        else if(dnp->dnp_rcv_data.rcv_data.struct_data.dest_addr_l==0xFE)
            dnp->dnp_broadcast_frame_flag = 0x11;
    }
    return processDnpLinkLayerData(dnp); //处理报文链路层
}

//====================================================================
//内部函数
//====================================================================
//--------------------------------------------------------------------
//   Function: processDnpLinkLayerData
//      Input: struct UART *dp:
//     Output: void
//     Return: int:
//Description: 链路层报文处理
//--------------------------------------------------------------------
int processDnpLinkLayerData(DNP *dnp)
{
    Uint8  lv_link_control, lv_link_func;
    Uint8  lv_current_fcb;
    Uint8  lv_err_flg=0;
    Uint8  dnp_send_data[250]; // 传输层数据长度最大249+1【不包括链路层的控制字、目标地址、和源地址，一起5个字节】
    
    //链路控制码
    lv_link_control = dnp->dnp_rcv_data.rcv_data.struct_data.link_control;      

    DNP_DEBUG("lv_link_control = %d  cur state[%u]", lv_link_control, dnp->cur_state);

    if (0 == DL_DIR(lv_link_control)) // 只接收主站的报文【DIR表示方向位，如果为1，表示为主站下发】
    {
        DNP_DEBUG("非主站报文");
        return -1;
    }
    // 获取链路层控制域功能码
    lv_link_func = DL_FUNC(lv_link_control); 

    // PRM: 源发标志位，置1表示为源发帧，置0表示为响应站  FCV: 链路层帧计数有效位，置1，帧计数有效
    if (   (0 != DL_PRM(lv_link_control))
        && (0 != DL_FCV(lv_link_control)))               
    {
        //判断链路层功能码是否为链路测试或者是带确认的用户数据，则需要判断帧计数位
        if ((lv_link_func==FUNC_TST_DLST) || (lv_link_func==FUNC_USER_DATA)) 
        {
            // 帧计数位
            lv_current_fcb = DL_FCB(lv_link_control);   /*正常情况FCB应该是1*/
            
            //如果FCV接收标志不为1的时候，如果FCB置1，则判断帧计数位翻转错误
            if ((0 == dnp->dnp_receive_first_fcv_flag) && (!lv_current_fcb))
            {
                DNP_DEBUG("Expect the FCB bit to be 1 after the RESET transaction");
                lv_err_flg = 1;
            } 
            //如果FCV接收标志位2的时候，如果当前FCB和上一次FCB为一样，则表示FCB没有正确翻转
            else if ((1 == dnp->dnp_receive_first_fcv_flag) && (lv_current_fcb == dnp->dnp_fcb_last))
            {
                DNP_DEBUG("FCB bit is the same with last frame data");
                lv_err_flg = 1;
            }
            else
            {
                dnp->dnp_receive_first_fcv_flag = 1;
                dnp->dnp_fcb_last = lv_current_fcb; // 记录当前FCB位
            }

            //处理异常
            if (lv_err_flg==1)
            {
                if(lv_link_func==FUNC_USER_DATA)        //带确认的请求用户数据
                {
                    if (dnp->dnp_receive_rest_link_flag==1)     //判断是否复位链路标志
                    {
                        sendMinLengthDnpFrame(dnp, FUNC_ACK); // 复位后仅确认返回，无用户数据
                    }
                    else    //没有复位链路
                    {
                        sendMinLengthDnpFrame(dnp, FUNC_NACK); // 未复位则否定
                    }
                }
                else
                {
                    sendMinLengthDnpFrame(dnp, FUNC_NACK); // 否定
                }
                return -1;
            }
        }
        else
        {
            sendMinLengthDnpFrame(dnp, FUNC_NOT_IMPLEMENTED); // 未完成
            DNP_DEBUG("FCB bit is valid, but neither SEND/CONFIRM User Data nor SEND/CONFIRM Test Link");
            return -1;
        }
    }
    else if(DL_PRM(lv_link_control))        //是源发站
    {
        //判断链路层功能码是链路测试或者请求用户数据
        if ((lv_link_func==FUNC_TST_DLST) || (lv_link_func==FUNC_USER_DATA)) // FCB位仅在测试链路或传送用户数据时有效
        {
            sendMinLengthDnpFrame(dnp, FUNC_NOT_IMPLEMENTED); // 未完成
            DNP_DEBUG("FCB bit is unvalid, but SEND/CONFIRM User Data or SEND/CONFIRM Test Link");
            return -1;
        }
    }

    // DNP_DEBUG("DL_PRM(lv_link_control) = %d", DL_PRM(lv_link_control));

    if(0 != DL_PRM(lv_link_control))
    {
        DNP_DEBUG("dnp->dl_retry = %d  dnp->dl_overtime_cnt = %d", dnp->dl_retry, dnp->dl_overtime_cnt);
        //判断链路层是否重发或者超时
        if(dnp->dl_retry&&dnp->dl_overtime_cnt)
        {
            DNP_DEBUG("waiting for dl confirm\n");
            return -1;
        }
        //处理链路层功能码
        switch(lv_link_func)
        {
            case FUNC_RESET_DL: // 复位远方链路
            {
                DNP_DEBUG("reset comm \n");
                dnp->dnp_receive_first_fcv_flag = 0;            //清空接收到第一个FCV标志
                dnp->dnp_receive_rest_link_flag = 1;            //复位链路完成标志
                sendMinLengthDnpFrame(dnp, FUNC_ACK);           // 确认
                break;
            }
            case FUNC_USER_DATA: // User Data  0x03   带确认的请求用户数据
            case FUNC_UNACK_DATA: // Unconfirmed User Data 0x04 不带确认的请求用户数据
            {
                //if((pDnp30->master_multi_conn_mode == 1) && (isLastDNPConnection(pDnp30->active_dnp_connection, dnp->conn_time_stamp) != 0))
                //{
                //    //检查是否是最新的连接
                //    sendMinLengthDnpFrame(dnp, FUNC_NACK);
                //    break;
                //}

                if ((lv_link_func==FUNC_USER_DATA) && (dnp->dnp_broadcast_frame_flag & 0x01)==0)     //请求用户数据并且不为广播帧
                {
                    // 收到复位标志后，才能回复SEND-CONFIRM数据，否则仅能回复SEND-UNCONFIRM
                    if (dnp->dnp_receive_rest_link_flag==1)
                    {
                        sendMinLengthDnpFrame(dnp, FUNC_ACK); // 先发确认回答
                        usleep(pDnp30->multi_delay_time*100); // 延时300ms
                    }
                    else
                    {
                        dnp->dnp_broadcast_frame_flag = 0; //清广播标志
                        sendMinLengthDnpFrame(dnp, FUNC_NACK); // 发送否定回答
                        DNP_DEBUG("SEND-CONFIRM user data must reset link previously");
                        return -1;
                    }
                }
                if (dnp->dl_retry)
                {
                    if (dnp->send_reset_flag == 0)
                    {
                        memcpy(&(dnp->dnp_deferred_rcv_data),&(dnp->dnp_rcv_data),sizeof(DNP_RCV_DATA));
                        dnp->has_deferred_req = 1;
                        sendResetLinkRpt(dnp);
                        return 0;
                    }
                    else
                    {
                        if (dnp->send_fcb_flag == 1)
                            dnp->link_control = FUNC_USER_DATA + B_PRM + B_FCV + B_FCB; // 本装置作为原发站
                        else
                            dnp->link_control = FUNC_USER_DATA + B_PRM + B_FCV; // 本装置作为原发站     
                        dnp->send_fcb_flag = 1 - dnp->send_fcb_flag;
                    }
                }
                else    
                    dnp->link_control = FUNC_UNACK_DATA + B_PRM; // 本装置作为原发站
                    
                if (processDnpTrLayerData(dnp)==0)      //处理传输层
                {
                    //此处把处理的报文发送,可能是重发数据，但是传输层序号改变
                    if(dnp->dnp_app_resend_flag==1)
                    {
                        dnp->ap_len = dnp->saved_ap_len;
                        dnp->ap_cur_len = 0;
                        dnp->dnp_app_resend_flag = 0;
                    }
                    
                    // 应用数据组帧
                    while(1)
                    {
                        if(dnp->ap_cur_len<dnp->ap_len)
                        {
                            sendDataMakePacket(dnp, dnp->dnp_send_data.data, dnp_send_data);
                            sendDnpData(dnp, dnp_send_data,APP_RESPONSE_CODE);
                        }
                        else
                        {
                            break;
                        }
                    }
                }
                else
                {
                    // 如果处理异常，发送否定回答
                    sendMinLengthDnpFrame(dnp, FUNC_NACK);
                }
                break;
            }
            case FUNC_REQ_DLKST: // REQUEST LINK STATUS
            {
                sendMinLengthDnpFrame(dnp, FUNC_ACK_DLKST);
                break;
            }
            case FUNC_TST_DLST: // TEST function for Link
            {
                // 收到复位标志后，才能回复确认，否则发送否定回答
                if (dnp->dnp_receive_rest_link_flag==1)
                {
                    sendMinLengthDnpFrame(dnp, FUNC_ACK); // 发确认回答
                }
                else
                {
                    sendMinLengthDnpFrame(dnp, FUNC_NACK); // 发送否定回答
                    DNP_DEBUG("TEST function for link，must reset link previously");
                    return -1;
                }
				break;
            }
            case FUNC_RESET_APP: // RESET User Data  复位用户 ,使用链路层确认应答
            {
                sendMinLengthDnpFrame(dnp, FUNC_NACK);
                break;
            }
            default:
            {
                sendMinLengthDnpFrame(dnp, FUNC_NOT_IMPLEMENTED);
                break;
            }
        }
    }
    else            //远方主站为从发站
    {
        // 本RTU超时发送链路状态请求数据需链路确认

        DNP_DEBUG("local is master [lv_link_func = %d]", lv_link_func);

        switch(lv_link_func)    
        {
            case FUNC_ACK: // 肯定确认
            {
                dnp->dl_overtime_cnt = 0;
                dnp->dl_retry_cnt = 0;
                if (dnp->has_deferred_req == 1)
                {
                    dnp->send_reset_flag = 1;
                    dnp->has_deferred_req = 0;
                    memcpy(&(dnp->dnp_rcv_data),&(dnp->dnp_deferred_rcv_data),sizeof(DNP_RCV_DATA));                    
                    return processDnpLinkLayerData(dnp);                    
                }
                break;
            }
            case FUNC_NACK: // 否定确认重发
            {
                dnp->has_deferred_req = 1;
                sendResetLinkRpt(dnp);
                break;
            }
            case FUNC_ACK_DLKST: // 链路状态
            {
				if (dnp->link_status_req_flag)
				{					
					dnp->dl_overtime_cnt = 0;
					dnp->dl_retry_cnt = 0;
					dnp->link_status_req_flag = 0;
				}
                break;
            }
            default:
            {
                break;
            }
        }
    }

    dnpCheckMsgToSend();

    return 0;
}

//--------------------------------------------------------------------
//   Function: processDnpTrLayerData
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: 传输层报文处理
//--------------------------------------------------------------------
int processDnpTrLayerData(DNP *dnp)
{

    if (0xC0 != (dnp->dnp_rcv_data.rcv_data.struct_data.th & 0xC0))//只接收一帧报文
    {
        DNP_DEBUG("只接收主站一帧报文");
        return -1;
    }

    if (0 != processDnpAppLayerData(dnp))   //处理应用层报文
    {
        DNP_DEBUG("应用层报文处理失败");
        return -1;
    }
    else
    {
        return 0;
    }
}

//--------------------------------------------------------------------
//   Function: processDnpAppLayerData
//      Input: DNP *dnp:
//     Output: void
//     Return: int: 0:成功或者不识别功能码、对象(会在IIN中标示)
//                     -1:其他异常
//Description: 应用层报文处理
//--------------------------------------------------------------------
int processDnpAppLayerData(DNP *dnp)
{
    Uint8  dnp_send_data[250];//传输层数据长度最大249+1
    int8 lv_ret=0;
    Uint8 ac = dnp->dnp_rcv_data.rcv_data.struct_data.ac;       //获取请求报文的应用层控制码
    Uint8 fc = dnp->dnp_rcv_data.rcv_data.struct_data.fc;       //获取请求报文的应用层功能码
    Uint8 same_flag = 0;
    
    //检查当前数据帧应用层对象是否和上一次相同
    if (memcmp(dnp->last_data_object, dnp->dnp_rcv_data.rcv_data.struct_data.data_object, MAX_DNP_APP_LAYER_NO_CRC_LEN - 2) == 0)
        same_flag  = 1;
    else
        memcpy(dnp->last_data_object, dnp->dnp_rcv_data.rcv_data.struct_data.data_object, MAX_DNP_APP_LAYER_NO_CRC_LEN - 2);
    
    if (0xC0 != (ac & 0xC0))//应用层只接收一帧报文
    {
        DNP_DEBUG("应用层只接收一帧报文");
        return -1;
    }
    
    dnp->cur_seq = APP_SEQ(ac);     //提取应用层发送序号

    // 根据当前状态来进行相应处理
    DNP_DEBUG("fc = %d  APP_UNS(ac) = %d  APP_SEQ(ac) = %d dnp_seq_sol_last = %d", 
        fc,
        APP_UNS(ac),
        APP_SEQ(ac),
        dnp->dnp_seq_sol_last
    );

    switch(dnp->cur_state)
    {
        case APP_STATE_SOL_CON: //请求确认状态, 响应主站请求后，等待主站确认
        {
            //判断下行报文是否为应用层确认功能码
            if ((APP_CONFIRM_CODE == fc)
             && (APP_UNS(ac) == 0)
             && (APP_SEQ(ac) == (dnp->dnp_seq_sol_last+16-1)%16))      
            {
                // 收到有效的响应
                DNP_DEBUG("app req ack");
                dnp->cur_seq ++;
                dnp->cur_seq &= A_SEQ1;
                dnp->sol_overtime_cnt = 0;
                dnp->cur_state = APP_STATE_IDLE;
				dnp->dnp_broadcast_frame_flag &= (~0x10);
				dnp->rec_broadcast_flag = 0; // 清广播报文标志
                delConfirmedNode(dnp);
            }
            else if ((APP_CONFIRM_CODE== fc) 
                  && (APP_UNS(ac) == 0)
                  && (APP_SEQ(ac) != (dnp->dnp_seq_sol_last+16-1)%16))
            {
                DNP_DEBUG("Seq of solicited response does not match!");
                DNP_DEBUG("dnp_seq_sol_last:%d,seq:%d\n",dnp->dnp_seq_sol_last,APP_SEQ(ac));
                return 0;
            }
            else if ((APP_CONFIRM_CODE == fc)
                  && (APP_SEQ2(ac)==1))
            {
                DNP_DEBUG("discard the unsol comfirm\n");
                return 0;
            }
            else if ((dnp->dnp_broadcast_frame_flag & 0x01)
                  || (APP_CONFIRM_CODE != fc))
            {
                // 新的REQ，删掉缓存中的报文，处理报文
                clearSolBuf(dnp);
            }
            else if ((APP_SEQ(ac) == (dnp->dnp_seq_sol_last+16-1)%16)            
                  && (same_flag == 1))
            {
                // 重复的报文
                dnp->dnp_app_resend_flag = 1;
                DNP_DEBUG("应用层序号和上帧一样，重发该帧数据");
            }
            else if (APP_SEQ(ac) == (dnp->dnp_seq_sol_last+16-1)%16)
            {
                // 序号一样，但是报文不一样                
                clearSolBuf(dnp);
            }
            break;
        }
        case APP_STATE_UNSOL_CON:       //非请确认状态
        {
            // DNP_DEBUG("state:APP_STATE_UNSOL_CON\n");
            // DNP_DEBUG("fc:0x%x,ac:0x%x\n",dnp->dnp_rcv_data.rcv_data.struct_data.fc,APP_SEQ2(dnp->dnp_rcv_data.rcv_data.struct_data.ac));
            // DNP_DEBUG("seq:0x%x,last_seq:0x%x\n",APP_SEQ(dnp->dnp_rcv_data.rcv_data.struct_data.ac),dnp->dnp_seq_unsol_last);

            // 收到非突发报文的响应
            if ((APP_CONFIRM_CODE == fc)
             && (APP_UNS(ac)==0))
            {
                if(APP_SEQ(ac) == dnp->dnp_seq_sol_last)
                {
                    dnp->cur_seq ++;
                    dnp->cur_seq &= A_SEQ1;
                    dnp->sol_overtime_cnt = 0;
                }
                else
                {
                    DNP_DEBUG("Wrong seq, discard it!");
                }
                return 0;
            }
            // 收到突发报文的响应
            else if ((APP_CONFIRM_CODE == fc)
                  && (APP_UNS(ac)==A_UNS))
            {
                if(APP_SEQ(ac) == dnp->dnp_seq_unsol_last)
                {
                    dnp->dnp_seq_unsol_last = (dnp->dnp_seq_unsol_last+1)&0x0f;
                    dnp->unsol_overtime_cnt = 0;
                    dnp->unsol_retry_cnt = 0;
                    dnp->cur_state = APP_STATE_IDLE;
                    DNP_DEBUG("DNP got unsol response, change state to IDLE\n");                  
                    if (dnp->rec_init_null_uns_con == 0)
                    {
                        dnp->rec_init_null_uns_con = 1;                        
                    }
                    else
                    {
                        delConfirmedNode(dnp);
                    }
                }
                else
                {
                    DNP_DEBUG("Wrong seq, discard it!");
                }
                return 0;
            }
            // 广播报文
            else if(dnp->dnp_broadcast_frame_flag&0x01)
            {
                dnp->has_deferred_req = 0;
                dnp->cur_state = APP_STATE_IDLE;
                // DNP_DEBUG("change state to APP_STATE_IDLE\n");
            }
            // 收到读命令
            else if ((APP_READ_CODE == fc) && (dnp->rec_init_null_uns_con == 1))
            {
                dnp->has_deferred_req = 1;
                memcpy(&(dnp->dnp_deferred_rcv_data),&(dnp->dnp_rcv_data),sizeof(DNP_RCV_DATA));
                return 0;
            }
            else
            {// 接收到非读的命令，处理命令后，继续等待非突发报文确认
                if (dnp->dnp_receive_first_app_flag == 0)
                {
                    dnp->dnp_receive_first_app_flag = 1;
                    dnp->dnp_app_resend_flag = 0;
                }
                dnp->has_deferred_req = 0;
            }
            break;
        }
        case APP_STATE_IDLE:    //空闲状态
        {
            if (dnp->dnp_receive_first_app_flag == 0)
            {
                dnp->dnp_receive_first_app_flag = 1;
                dnp->dnp_app_resend_flag = 0;
                dnp->dnp_seq_sol_last = APP_SEQ(ac);
            }
            else if ((APP_SEQ(ac) == (dnp->dnp_seq_sol_last+16-1)%16)
                  && (APP_CONFIRM_CODE != fc)
                  && (same_flag == 1))
            {
                dnp->dnp_app_resend_flag = 1;
                DNP_DEBUG("seq:0x%x,last_seq:0x%x\n",APP_SEQ(ac),dnp->dnp_seq_sol_last);
                DNP_DEBUG("master retry !!!");
                break;
            }
            if (APP_CONFIRM_CODE == fc)
            {
                return 0;
            }               
            break;
        }
    }
    
    // 应用层重发，则无需往下处理
    if (dnp->dnp_app_resend_flag == 1)
    {
        return 0;
    }

    dnp->ap_len = 0;//前面所有直接发送的报文长度都是5，只有应用层报文长度不定，故在此处清零
    dnp->ap_cur_len = 0;

    if (0 != APP_CON(ac) )//要求发确认帧
    {
        //先发确认帧，再接着处理应用数据
        dnpSendAppData(dnp, APP_CONFIRM_CODE);
        sendDataMakePacket(dnp, dnp->dnp_send_data.data, dnp_send_data);
        sendDnpData(dnp, dnp_send_data,APP_RESPONSE_CODE);
        usleep(pDnp30->multi_delay_time*100);
    }

    //处理应用功能码
    switch (fc)
    {
        case  APP_RECORD_CURRENT_TIME_CODE:         //处理记录当前时间        
            if(processDnpRecordTime(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_DELAY_MEASUREMENT_CODE:           //处理延时测量
            if(processDnpDelayMeasure(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_WRITE_CODE:                       //处理写数据
            if(processDnpWrite(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_CONFIRM_CODE:                     // 确认函数在前面调用，此处也有可能调用，比如两个连续确认帧（可能序号相同）或者单发确认帧
            if(processDnpConfirm(dnp)!=0)
            {
                return -1;
            }
            else if (dnp->ap_len == 0)
            {
                return 0;
            }
            break;
        case  APP_READ_CODE:                        //读数据
            if(processDnpRead(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_SELECT_CODE:                      //遥控选择
            if(dnp->disable_analog_output == 1)
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
            }
            else
            {
                if(processDnpSelect(dnp)!=0)
                {
                    return -1;
                }
            }
            break;
        case  APP_OPERATE_CODE:                     //遥控执行
            if(dnp->disable_analog_output == 1)
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
            }
            else
            {
                if(processDnpOperate(dnp)!=0)
                {
                    return -1;
                }
            }
            break;
        case  APP_DIRECT_OPERATE_CODE:              //直控，带确认
            if(processDnpDirectOperate(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_DIRECT_OPERATE_NO_RESP_CODE:      //直控不带确认
            if(processDnpDirectOperateNoRe(dnp)!=0)
            {
                return -1;
            }    
            if (dnp->dnp_broadcast_frame_flag&0x01) // 同时清应用层收到广播报文标志
            {
                dnp->dnp_broadcast_frame_flag |= 0x02;
                dnp->dnp_broadcast_frame_flag &= (~0x01);
            }
            return 0;
            break;

        case  APP_COLD_RESTART_CODE:                    //冷启动
        case  APP_WARM_RESTART_CODE:                    //暖启动
            if(dnp->disable_cold_restart != 1)
            {
                if(processDnpColdRestart(dnp)!=0)
                {
                    return -1;
                }
            }
            else
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
            }
            break;
        case  APP_START_APP_CODE:                       //启动应用程序
            if(processDnpStart(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_STOP_APP_CODE:                        //停止应用程序
            if(processDnpStop(dnp)!=0)
            {
                return -1;
            }
            break;
        case  APP_ENABLE_UNSOLICITED_CODE:              //允许非请响应
        case  APP_DISABLE_UNSOLICITED_CODE:             //禁止非请响应
            if(processDnpUnsolicited(dnp)!=0)
            {
                return -1;
            }
            break;
        case APP_ASSIGN_CLASS_CODE:                     //分配事件
            if(processDnpAssignClass(dnp)!=0)
            {
                return -1;
            }
            break;
        default:
            DNP_DEBUG("接收报文应用功能码FC = 0x%02X不能处理", fc);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
    }

    dnpSendAppData(dnp, APP_RESPONSE_CODE);

    return lv_ret;
}

/**
 * @brief   获取链表中节点个数
 * @param   DNP实例
*/
int dnpHasAsdu1(DNP *dnp)
{
    return dnp->l1_list_buf->buf_num;
}

/**
 * @brief   从读响应链表中获取一个节点，并将节点从链表中删除。
 * @param   DNP实例
 * @param   节点数据
 * @return  返回节点数据长度
*/
int dnpGetAsdu1(DNP *dnp, char *asdu)
{
    int size=0;

    pthread_mutex_lock(&(dnp->l1_mutex));
    if(dnp->l1_list_buf->buf_num)
    {
        size = dnp->l1_list_buf->head->size;
        memcpy(asdu,dnp->l1_list_buf->head->data,size);
        delListBuf(dnp->l1_list_buf);           //删除链表头结点
    }
    pthread_mutex_unlock(&(dnp->l1_mutex));

    return size;
}


/**
 * @brief   往读响应链表中增加一个节点
 * @param   DNP实例
 * @param   节点数据
 * @param   节点数据长度
 * @return  增加成功返回0，失败返回-1
*/
int dnpAddL1ListBufWithCheck(DNP *dp,char* buf,int size)
{
    int r;
    if((dp == NULL) || (buf == NULL) || (size <= 0)) return (r = 0);

    if(dp->active)
    {
        pthread_mutex_lock(&(dp->l1_mutex));
        addListBuf(dp->l1_list_buf,buf,0,0,size);
        pthread_mutex_unlock(&(dp->l1_mutex));
        r = -1;
    }
    else r = 0;
    
    dnpCheckMsgToSend();

    return r;
}


//************************************
//   Function: checkUartData
//      Input: UART *dp
//     Output:
//     Return:
//Description: 检查当前串口总线上是否有数据
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int checkUartData(struct UART *dp)
{
    int retval;
    fd_set rfds;
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;

    FD_ZERO(&rfds);
    FD_SET(dp->com_fd,&rfds);
    retval = select(dp->com_fd+1,&rfds,NULL,NULL,&tv);
    if(retval == -1)
    {
        DNP_DEBUG("select()");
        return NORMAL_ERROR;
    }
    else if(retval)
    {
        DNP_DEBUG("has_data\n");
        dp->has_data = 1;
    }
    else
    {
        dp->has_data = 0;
    }
    return NORMAL_SUCCESS;
}

//************************************
//   Function: collisionDetection
//      Input: UART *dp
//     Output:
//     Return:
//Description: 冲突检测，检测到串口上没有数据数据后，延时上送
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int collisionDetection(struct UART *dp)
{
    Uint32 lv_random_time;
    struct timeval sys_timeval;

    if(NORMAL_ERROR==checkUartData(dp))
        return NORMAL_ERROR;
    
    // 如果串口有数据的情况下，等到串口无数据后，再等待随机时间
    if (dp->has_data)
    {
        do 
        {
            checkUartData(dp);
        } while(dp->has_data);
        gettimeofday(&sys_timeval,NULL);
        srand(sys_timeval.tv_usec);
        lv_random_time = (int)(1000.0*((dp->max_delay_time-dp->min_delay_time)*rand()/RAND_MAX+dp->min_delay_time));
        DNP_DEBUG("collisionDetection, sleep %ld ms\n",lv_random_time);
        usleep(lv_random_time*1000);        
    }
    return NORMAL_SUCCESS;
}

//************************************
//   Function: HandleTimeTask
//      Input: DNP *dnp
//     Output:
//     Return:
//Description: 处理定时任务，突发报文，超时等。
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int HandleTimeTask(DNP *dnp)
{
    Uint8  dnp_send_data[250]; // 传输层数据长度最大249+1
    struct timespec lv_elapse_time;
        
    // 判断突发报文使能定值是否发生变化
    if(dnp->unsol_en!=dnp->unsol_en_old)
    {
        dnp->unsol_en_old = dnp->unsol_en;
        DNP_DEBUG("dnp->unsol_en[%d]", dnp->unsol_en);
        if(dnp->unsol_en==1)
        {
            dnp->en_class1_unsol = 1;
            dnp->en_class2_unsol = 1;
            dnp->en_class3_unsol = 1;
        }
        else
        {
            dnp->en_class1_unsol = 0;
            dnp->en_class2_unsol = 0;
            dnp->en_class3_unsol = 0;
        }
    }

    //递减遥控超时计数器
    if(dnp->telectrl_check.overtime_cnt)
    {
        dnp->telectrl_check.overtime_cnt--;
        // printf("telectrl_check.overtime_cnt[%u] \n", dnp->telectrl_check.overtime_cnt);
    }
    /*递减遥控控制权保活计数器*/
    if(dnp->telectrl_check.usKeepAliveControl)
    {
        dnp->telectrl_check.usKeepAliveControl--;
        log_trace("usKeepAliveControl: %d", dnp->telectrl_check.usKeepAliveControl);
        if(dnp->telectrl_check.usKeepAliveControl == 1)
        {
            TRACE_EXCEPTION("Release remote control authority");
            dnp->telectrl_check.ucHaveControl = 0;  /*释放遥控控制权*/
            dnp->telectrl_check.usKeepAliveControl = 0;
        }
    }    

    //遍历闭锁节点，递减闭锁超时计数器
    if((pDnp30->ctrl_bs_mode > 0) || (pDnp30->ctrl_bs_mode <= 1))
    {
        listIter *iter = listGetIterator(dnp->bs_remote_ctrl_list, AL_START_HEAD);
        if(iter)
        {
            listNode *node;
            DNP_TELE_CHECK_STR *data;
            while ((node = listNext(iter)))
            {
                data = (DNP_TELE_CHECK_STR *)node->value;
                if(data)
                {
                    data->bs_overtime_cnt--;
                    //DNP_DEBUG("bs_overtime_cnt = %d" ,data->bs_overtime_cnt);
                    if(data->bs_overtime_cnt == 0)
                    {
                        //DNP_DEBUG("BS REMOTE TIMEOUT >> [index = %d]", data->dnp_index[0]);
                        listDelNode(dnp->bs_remote_ctrl_list, node);
                        usleep(5000);
                        pDnp30->to_dsp_do_val = -1;
                        writeOutVarVal(&pDnp30->to_dsp_do_val);
                    }
                }
            }
        }
    }


    // 倒数到1s时认为超时,(实际超时时间为TELE_OVERTIME-1)
    if(dnp->telectrl_check.overtime_cnt==1)       
    {
        dnp->telectrl_check.status = 1;            // 设置遥控超时标志
        dnp->telectrl_check.write_num[0] = 0;
        dnp->telectrl_check.write_num[1] = 0;
        dnp->telectrl_check.in_progress = 0;
        dnp->telectrl_check.usKeepAliveControl = 0; /*遥控超时，释放遥控控制权*/
        DNP_DEBUG("Telectrl has timed out!");
        printf("Telectrl has timed out! \n");
    }

    if(dnp->telectrl_check.bs_overtime_cnt == 1)
    {
        dnp->telectrl_check.bs_overtime_cnt = 0;
        DNP_DEBUG("Remote control BS relieve");
    }

    //递减遥调超时计数器
    if(dnp->teleregulate_check.overtime_cnt)
    {
        dnp->teleregulate_check.overtime_cnt--;
        printf("teleregulate_check.overtime_cnt[%u] \n", dnp->teleregulate_check.overtime_cnt);
    }   

    // 倒数到1s时认为超时,(实际超时时间为TELE_OVERTIME-1)
    if(dnp->teleregulate_check.overtime_cnt==1)   
    {
        dnp->teleregulate_check.status = 1;        // 请求超时
        dnp->teleregulate_check.write_num[0] = 0;
        dnp->teleregulate_check.write_num[1] = 0;
        dnp->teleregulate_check.in_progress = 0;
        DNP_DEBUG("Teleregulate has timed out!");
        printf("Teleregulate has timed out! \n");
    }

    // DNP_DEBUG("extern_set_time_enable = %d", *pDnp30->p_extern_set_time_enable);
    
    // 对时允许
    if ((*(pDnp30->p_extern_set_time_enable)&0x01) && (dnp->time_synch_interval!=0))
    {
        if (dnp->timesyn_interval_cnt !=0 )
            dnp->timesyn_interval_cnt--;                  // 对时间隔计数
        if (dnp->timesyn_interval_cnt == 1)               // 倒数到1时认为超时
        {
            dnp->dnp_request_timesyn_flag = 1;            // 请求对时
            dnp->dnp_request_timesyn_cnt++;
        }
        
        // 如果定值time_synch_interval由0到有效或者B码对时无效等，则马上请求对时；其他值，则重新计数
        if (dnp->time_synch_interval != dnp->time_synch_interval_old)
        {
            if (dnp->time_synch_interval_old == 0)
            {
                dnp->dnp_request_timesyn_flag = 1;            // 请求对时
            }
            else
            {
                dnp->timesyn_interval_cnt = dnp->time_synch_interval*1000/TIMER_MS + 1;
            }
            dnp->time_synch_interval_old = dnp->time_synch_interval;
        }
    }
    else // 如果修改定值time_synch_interval到0或者有B码对时等，则马上取消对时
    {
        dnp->timesyn_interval_cnt = 0;
        dnp->dnp_request_timesyn_flag = 0;
        dnp->dnp_request_timesyn_cnt = 0;
        dnp->time_synch_interval_old = 0;
    }


    if ((dnp->unsol_overtime_cnt > 1))
    {
        dnp->unsol_overtime_cnt--;                  // 突发报文响应超时
    }   
        
    if (dnp->sol_overtime_cnt >1 )
    {
        dnp->sol_overtime_cnt--;                    // 应用层超时
    }
    
    if ((dnp->dl_retry)&&(dnp->dl_overtime_cnt > 1))
    {
        dnp->dl_overtime_cnt--;                    // 链路层超时

        // 链路层超时
        if(dnp->dl_overtime_cnt == 1)
        {
            if(dnp->dl_retry_cnt < dnp->dl_retry)
            {
                dnp->dl_overtime_cnt = dnp->dl_timeout*1000/TIMER_MS + 1;
                dnp->dl_retry_cnt++;
                resendDnpData(dnp);
                DNP_DEBUG("dnp dl timeout, resend data\n");
            }
            else
            {
                dnp->dl_overtime_cnt = 0;
                dnp->dl_retry_cnt = 0;
                dnp->send_reset_flag = 0;
            }
            return NORMAL_SUCCESS;
        }
    }     

    // 扫描清除报告
    if (dnp->event_rpt_cleared != *(pDnp30->p_event_rpt_cleared))
    {
        *(dnp->p_sram_dnp_trip_addr) = pDnp30->p_sram_trip_file->header.rpt_addr;
        *(dnp->p_sram_dnp_selfsuperv_addr) = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
        *(dnp->p_sram_dnp_binchg_addr) = pDnp30->p_sram_binchg_file->header.rpt_addr;
        
        // 清除报告
        dnpDelEventBuf(dnp);        
        dnp->event_rpt_cleared = *(pDnp30->p_event_rpt_cleared);
    }

    // 收到冷启动标志，目前为清除进程缓存（以后可以重启DNP进程）
    if (dnp->dnp_cold_restart_flag == 1)
    {
        // 延时50ms
        lv_elapse_time.tv_sec  = 0;
        lv_elapse_time.tv_nsec = 50000000;
        nanosleep(&lv_elapse_time, NULL);
        dnp->dnp_cold_restart_flag = 0;
        dnpResetFlag(dnp);          //复位DNP标志
    }

    // // 将SOE信号发送到缓存
    // if (pDnp30->master_conn_mode != 1)
    // {
    //     /*单连接模式, 所有连接使用同一个事件缓冲区*/
    //     // TRACE_EXCEPTION_PRINT("dnp conn seq[%d]  global conn seq[%d]", dnp->conn_seq, pDnp30->g_conn_seq);
    //     if((dnp->conn_seq == pDnp30->g_conn_seq) || (pDnp30->g_conn_num == 1))
    //     {
    //         /*只有最新的连接才上送非请响应*/
    //         ProcessUnsolRpt(dnp);
    //     }
    // }
    // else
    // {
    //     /*多连接模式, 每个连接使用各自的事件缓冲区*/
    //     ProcessUnsolRpt(dnp);
    // }

    ProcessUnsolRpt(dnp);

    switch(dnp->cur_state)
    {
        //从站是请求确认状态
        case APP_STATE_SOL_CON:         
        {
            if (dnp->sol_overtime_cnt == 1)              // 倒数到1s时认为超时,(实际超时时间为sol_overtime_cnt-1)，清除缓存
            { // 超时到了，不发送重试，报文也留着
                DNP_DEBUG("solid confirmation has timed out!");
                clearSolBuf(dnp);
            }
            break;
        }
        //从站是非请确认状态
        case APP_STATE_UNSOL_CON:
        {
            // 等待初始突发报文响应时暂不处理后续逻辑
            if (dnp->rec_init_null_uns_con == 0)
            {
                if (dnp->unsol_overtime_cnt == 1)
                {
                    DNP_DEBUG("Initial Unsolid confirmation has timed out!");
                    sendInitUnsResponse(dnp);
                }
                break;
            }
            if ((dnp->en_class1_unsol==0) && (dnp->en_class2_unsol==0) && (dnp->en_class3_unsol==0))
            {
                dnp->cur_state = APP_STATE_IDLE;
            }
            else if (dnp->unsol_overtime_cnt == 1)              // 倒数到1s时认为超时,(实际超时时间为unsol_overtime_cnt-1)，清除缓存
            {
                DNP_DEBUG("Unsolid confirmation has timeout!");
                resetPresendNode(dnp);
                if ((dnp->has_deferred_req == 0))
                {
                    if(genrtUnsRptFromList(dnp))
                    {
                        // 设置超时计数器
                        if (dnp->unsol_retry_cnt < (dnp->unsol_retry-1))
                        {
                            dnp->unsol_overtime_cnt = dnp->al_timeout*1000/TIMER_MS+1;
                            dnp->unsol_retry_cnt++;
                        }
                        else
                        {
                            dnp->unsol_overtime_cnt = dnp->unsol_offl_tout*1000/TIMER_MS+1;
                        }
                    }
                }
                else
                {
                    dnp->unsol_overtime_cnt = 0;
                    dnp->unsol_retry_cnt = 0;
                    dnp->cur_state = APP_STATE_IDLE;
                }
            }
            break;
        }
        //从站在空闲状态
        case APP_STATE_IDLE:
        {           
           // DNP_DEBUG("dnp->rec_init_null_uns_con = %d ", dnp->rec_init_null_uns_con);
            // 等待初始突发报文响应时暂不处理后续逻辑
            if (dnp->rec_init_null_uns_con == 0)
            {
                if (dnp->unsol_overtime_cnt == 1)
                {
                    DNP_DEBUG("Initial Unsolid confirmation has timed out!");
                    sendInitUnsResponse(dnp);
                }
                break;
            }
            if ((dnp->en_class1_unsol==0)&&(dnp->en_class2_unsol==0)&&(dnp->en_class3_unsol==0))
            {
                DNP_DEBUG("no unsol class");
                break;
            }
            // 检查是否有推迟的读请求
            if (dnp->has_deferred_req == 1)
            {
                // DNP_DEBUG("handle deferred read req\n");
                // memcpy(&(dnp->dnp_rcv_data),&(dnp->dnp_deferred_rcv_data),sizeof(DNP_RCV_DATA));
				// dnp->cur_seq = APP_SEQ(dnp->dnp_rcv_data.rcv_data.struct_data.ac);    
				// DNP_DEBUG("dnp->cur_seq=%d\n", dnp->cur_seq);
                // processDnpRead(dnp);
                // dnpSendAppData(dnp, APP_RESPONSE_CODE);
                // sendDataMakePacket(dnp, dnp->dnp_send_data.data, dnp_send_data);
                // sendDnpData(dnp, dnp_send_data,APP_RESPONSE_CODE);
                dnp->has_deferred_req = 0;
            }
            // SOE缓存中有数据
            // printf("event num = %d \n", dnp->event_list_buf->buf_num);
#ifdef ENABLE_LOG
        //log_trace("event num = %d", dnp->event_list_buf->buf_num);
#endif
            if ((dnp->event_list_buf->buf_num))     
            {
                log_trace("has event >> event num: %d", dnp->event_list_buf->buf_num);
                if (genrtUnsRptFromList(dnp))
                {
                    //设置超时
                    dnp->cur_state = APP_STATE_UNSOL_CON;
                    dnp->unsol_overtime_cnt = dnp->al_timeout*1000/TIMER_MS+1;
                    dnp->unsol_retry_cnt = 0;
                }
            }
            break;
        }
    }

     // 判断是否需要输出客户端信息
    if(dnp->print_app_info_cnt != dnp->print_app_info_cnt_old)
    {
        dnp->print_app_info_cnt_old = dnp->print_app_info_cnt;
        printAppCommInfo(dnp);
        printUnsolList(dnp);
    }
    return 0;
}

//************************************
//   Function: AddOneUnsToList
//      Input: DNP *dnp
//      Input: UNS_ITEM *p_uns_item
//     Output:
//     Return:
//Description: 突发报文发送到缓存
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int AddOneUnsToList(DNP *dnp,UNS_ITEM *p_uns_item)
{
	if (dnp->event_list_buf->buf_num >= dnp->buf_size)
    {
        return -1;
        // log_trace("event buffer overflow");
        // delListBuf(dnp->event_list_buf);    //如果出现缓冲区溢出，则删除最早的那个突发消息
    }
    return addListBuf(dnp->event_list_buf,p_uns_item,p_uns_item->type,p_uns_item->class,sizeof(UNS_ITEM));
}

//************************************
//   Function: ProcessUnsolRpt
//      Input: DNP *dnp
//     Output:
//     Return:
//Description: 处理SOE，从sram中将SOE保存到listbuf中
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************

int ProcessUnsolRpt(DNP *dnp)
{
    Uint8 i,lv_class,lv_unso;
    EVENT_FILE *sram_event_file=NULL;
    Uint16 act_index=0;
    EVENT_CONTENT *p_event_rpt=NULL;
    Uint16 *p_sram_rpt_addr,*p_item_index;
    UNS_ITEM lv_uns_item;
    float   lv_analog=0,telemeter_diff=0;
    ITEM_INFO *p_item;
    int ret,refer_table_num;//lv_factor;
    soe_sync_item   sync_soe_item;      //同步soe

    // 缓冲区溢出，则不判动作报文
    if(dnp->buffer_overflow)
    {
        TRACE_NET("dnp->buffer_overflow");
        return NORMAL_SUCCESS;
    }
    
    // 处理变位SOE
    for(i=0;i<3;i++)
    {
        if(i==0)
        {
            p_sram_rpt_addr = dnp->p_sram_dnp_selfsuperv_addr;
            sram_event_file = pDnp30->p_sram_selfsuperv_file;
            p_item_index = dnp_map[dnp->map_index].p_selfsuperv_item_index;
            refer_table_num = pDnp30->selfsuperv_refer_table->num;          //自检引用表数量
        }
        else if(i==1)
        {
            p_sram_rpt_addr = dnp->p_sram_dnp_binchg_addr;
            sram_event_file = pDnp30->p_sram_binchg_file;
            p_item_index = dnp_map[dnp->map_index].p_binchg_item_index;
            refer_table_num = pDnp30->binchg_refer_table->num;             //变位引用表数量
        }
        else
        {
            p_sram_rpt_addr = dnp->p_sram_dnp_trip_addr;
            sram_event_file = pDnp30->p_sram_trip_file;
            p_item_index = dnp_map[dnp->map_index].p_trip_item_index;
            refer_table_num = pDnp30->trip_refer_table->num;                //动作引用表数量
        }
        p_event_rpt = &(sram_event_file->content[*p_sram_rpt_addr]);

        while((*p_sram_rpt_addr)!=sram_event_file->header.rpt_addr)
        {
            p_event_rpt = &(sram_event_file->content[*p_sram_rpt_addr]);
            TRACE_NET("p_event_rpt->item_index[%u]  refer_table_num[%u]", p_event_rpt->item_index, refer_table_num);
            if(p_event_rpt->item_index>=refer_table_num)            //检查引用表数量是否超范围
            {
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
                continue;
            }
            act_index = p_item_index[p_event_rpt->item_index];
            TRACE_NET("act_index[%u] dnp_map[dnp->map_index].bi_item.num[%u]", act_index, dnp_map[dnp->map_index].bi_item.num);
            if(act_index>=dnp_map[dnp->map_index].bi_item.num)
            {
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
                continue;
            }

            lv_class = dnp->p_bi_class[act_index];      //哪一类数据
            lv_unso = dnp_map[dnp->map_index].bi_item.item[act_index].unso; //数据点是否支持突发

            TRACE_NET("lv_class: %d", lv_class);
            if((lv_class<1)||(lv_class>3))
            {
                TRACE_NET("soe index %d is not registered\n",p_event_rpt->item_index);
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
                continue;
            }
            TRACE_NET("valid[%d]", dnp_map[dnp->map_index].bi_item.item[act_index].valid);
            if(dnp_map[dnp->map_index].bi_item.item[act_index].valid==0)
            {
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
                continue;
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
            lv_uns_item.kind = i;
            lv_uns_item.addr = *(p_sram_rpt_addr);

            //时间信息
            lv_uns_item.new_time_val.tv_sec = p_event_rpt->rpt_time_s;
            lv_uns_item.new_time_val.tv_usec = p_event_rpt->rpt_time_ms*1000;
            lv_uns_item.new_time_val.tv_sec += 28800;

            // TRACE_NET("Event >> index = [%u]  name = [%s] class = [%u] value = [%u] time[%u %u]"  , lv_uns_item.index,
            //                                                                                         lv_uns_item.name,
            //                                                                                         lv_uns_item.class,
            //                                                                                         lv_uns_item.value,
            //                                                                                         lv_uns_item.new_time_val.tv_sec,
            //                                                                                         lv_uns_item.new_time_val.tv_usec);
            //clay
            
            #if (ENABLE_SOE_SYNC == 1)
            TRACE_NET("suspend SOE num [%u]", dnp->suspend_sync_soe_list->len);
            if(dnp->suspend_sync_soe_list->len > 0)
            {
                //如果同步soe列表不为空，则说明发生过主备切换
                TRACE_NET("An active/standby switchover occurs. Procedure");
                int flag = 0;
                listNode *suspend_soe_node;
                listNode *confirm_soe_node;
                soe_sync_item *p_sync_soe_item;
                listIter *iter = listGetIterator(dnp->suspend_sync_soe_list, AL_START_TAIL);
                while ((suspend_soe_node = listNext(iter)))
                {
                    p_sync_soe_item = (soe_sync_item *)suspend_soe_node->value;
                    TRACE_NET("++++++++check suspend list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
                                                                                              p_sync_soe_item->soe_index,
                                                                                              p_sync_soe_item->soe_name,
                                                                                              p_sync_soe_item->soe_val,
                                                                                              p_sync_soe_item->soe_sec,
                                                                                              p_sync_soe_item->soe_usec);
                
                    if((p_sync_soe_item->soe_index == lv_uns_item.index)             && 
                       (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)    &&
                       (p_sync_soe_item->soe_val == lv_uns_item.value)               &&
                       (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec) &&
                       (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
                    {  
                        //判断SOE名称和索引是否一致
                        TRACE_NET("SOE is in the suspended list");
                        flag = 1;
                        free(iter);
                        break;
                    }
                }
                if(flag != 1)
                {
                    TRACE_NET("SOE is not in the suspent list");
                }

                TRACE_NET("confirm SOE num [%u]", dnp->confirm_sync_soe_list->len);
                if((flag == 1) && (dnp->confirm_sync_soe_list->len > 0))
                {
                    iter = listGetIterator(dnp->confirm_sync_soe_list, AL_START_TAIL);
                    while ((confirm_soe_node = listNext(iter)))
                    {
                        p_sync_soe_item = (soe_sync_item *)confirm_soe_node->value;
                        TRACE_NET("++++++++check confirm list  Event >> index = [%u]  name = [%s]  value = [%u] time[%u %u]", 
                                                                            p_sync_soe_item->soe_index,
                                                                            p_sync_soe_item->soe_name,
                                                                            p_sync_soe_item->soe_val,
                                                                            p_sync_soe_item->soe_sec,
                                                                            p_sync_soe_item->soe_usec);

                        if((p_sync_soe_item->soe_index == lv_uns_item.index)            && 
                           (strcmp(p_sync_soe_item->soe_name, lv_uns_item.name) == 0)   &&
                           (p_sync_soe_item->soe_val == lv_uns_item.value)              &&
                           (p_sync_soe_item->soe_sec == lv_uns_item.new_time_val.tv_sec)&&
                           (p_sync_soe_item->soe_usec == lv_uns_item.new_time_val.tv_usec))
                        {
                            //判断SOE名称和索引是否一致
                            TRACE_NET("SOE is in the confirmation list");
                            flag = 2;
                            free(iter);
                            break;
                        }
                    }
                }
                else
                {
                    TRACE_NET("SOE is not in the confirmation list");
                }
                
                if(flag == 2)
                {
                    *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);  
                    continue;
                }
            }

            memset(&sync_soe_item, 0, sizeof(sync_soe_item));
            strcpy(sync_soe_item.soe_name, dnp_map[dnp->map_index].bi_item.item[act_index].p_signal_desc->name);
            sync_soe_item.soe_index = lv_uns_item.index;
            sync_soe_item.soe_sec = lv_uns_item.new_time_val.tv_sec;
            sync_soe_item.soe_usec = lv_uns_item.new_time_val.tv_usec;
            sync_soe_item.soe_val = lv_uns_item.value;
            sync_soe_item.soe_kind = TI_SOE_SUSPEND;
            //发送挂起的soe到备机
            Uint8 type;
            switch (i)
            {
            case 0: type = SOE_TYPE_SELFSUPERV; break;
            case 1: type = SOE_TYPE_BINCHG;     break;
            case 2: type = SOE_TYPE_TRIP;       break;
            default: type = 0xff;               break;
            }
            DNP_DEBUG("dev_mode[%u] \n", *pDnp30->dev_mode);
            if (1)  //*pDnp30->dev_mode == 1
            {
                /* code */
                sync_soe_to_standby(TI_SOE_SUSPEND, type, dnp->console_index, 1, sync_soe_item);
            }
            #endif

            if((DNP_compareSOE(&dnp->suspend_SOE_Vector, lv_uns_item) == 1) &&
               (DNP_compareSOE(&dnp->confirm_SOE_Vector, lv_uns_item) == 1))
            {
                DNP_DEBUG("SOE IS EXIST");
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);  
                continue;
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
                switch (i)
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

#if (ENABLE_LOG)
    char ipstring[32];
    log_trace("DI Changer >>masterIP: %s rpt_no: %d name: %s index: %d type: %d class: %d unso: %d Time: %d.sec %d.usec value: %d addr: 0x%x kind: %d", 
            IPAddrToString(dnp->master_ip, ipstring),
            p_event_rpt->rpt_item_no,
            lv_uns_item.name,
            lv_uns_item.index,
            lv_uns_item.type,
            lv_uns_item.class,
            lv_uns_item.unso,
            lv_uns_item.new_time_val.tv_sec,
            lv_uns_item.new_time_val.tv_usec,
            lv_uns_item.value,
            lv_uns_item.addr,
            lv_uns_item.kind);

#endif
            Uint8 isUnsol = 1;  //是否突发

            if(pDnp30->master_conn_mode != 1) /*如果是单链接模式，则判断主站优先级*/
            {
                Uint8 i;
                Uint8 console_grp = (dnp->console_index / 4); //控制台每4个主站IP为一组。一共4组

                if(dnp->telectrl_check.ucHaveControl != 1)
                {
                    Uint8 console_grp_start = console_grp * 4;
                    Uint8 console_grp_end = console_grp * 4 + 4;
                    for ( i = console_grp_start; i < console_grp_end; i++)  /*遍历组内其他成员是否有控制权，如果有，则不发送变位报告*/
                    {
                        // log_trace("consoleIndex: %d  ucHaveControl: %d", i, tcp_console[i].dnp->telectrl_check.ucHaveControl);
                        if(tcp_console[i].dnp->console_index == dnp->console_index) continue;   /*跳过自己*/
                        if((tcp_console[i].dnp->active != 0) && (tcp_console[i].dnp->telectrl_check.ucHaveControl == 1))
                        {
                            isUnsol = 0;
                        }
                    }

                    /*检查优先级，如果有更高优先级是活动的，则不发送变位报告*/
                    for ( i = console_grp_start; i < dnp->console_index; i++)
                    {
                        if(tcp_console[i].dnp->active != 0) /*如果比当前控制台优先级更高的是激活的*/
                        {
                            isUnsol = 0;
                        }
                    }
                }
                log_trace("consoleIndex: %d isUnsol: %d", dnp->console_index, isUnsol); 
            }

            if(isUnsol == 1)
                ret = AddOneUnsToList(dnp, &lv_uns_item);
            else
                ret = 0;
            
            dnp->buf_num = dnp->event_list_buf->buf_num;
            if(ret<0)
            {
                log_trace("DNP 缓存溢出\n");
                dnp->buffer_overflow = 1;
                return NORMAL_SUCCESS;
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
                *(p_sram_rpt_addr) = (*(p_sram_rpt_addr)+1)&(sram_event_file->header.rpt_num-1);
            } 
        }
    }

    #if (ENABLE_SOE_SYNC == 1)
        if((dnp->suspend_sync_soe_list->len > 0)) 
        {
            listEmpty(dnp->suspend_sync_soe_list);
        }
        if(dnp->confirm_sync_soe_list->len > 0) 
        {
            listEmpty(dnp->confirm_sync_soe_list);
            dnp->last_dnp_trip_addr = pDnp30->p_sram_trip_file->header.rpt_addr;
            dnp->last_dnp_selfsuperv_addr = pDnp30->p_sram_selfsuperv_file->header.rpt_addr;
            dnp->last_dnp_binchg_addr = pDnp30->p_sram_binchg_file->header.rpt_addr;
            sync_fini_ack(dnp->console_index);
        }
    #endif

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


    //检查遥测越限
    // DNP_DEBUG("check annlog over");
    // DNP_DEBUG("NUM = %d", dnp_map[dnp->map_index].ai_item.num);

    #if 0
    for(i=0;i<dnp_map[dnp->map_index].ai_item.num;i++)
    {
        if(dnp_map[dnp->map_index].ai_item.item[i].valid==0)
        {
            DNP_DEBUG("dnp_map[dnp->map_index].ai_item.item[i].valid==0");
            continue;
        }
        if(dnp->p_ai_map_rel[i].in_buffer==1)
        {
            DNP_DEBUG("dnp->p_ai_map_rel[i].in_buffer==1");
            continue;
        }
        lv_class = dnp->p_ai_map_rel[i].class;        
        if((lv_class<1)||(lv_class>3))
        {
            DNP_DEBUG("(lv_class<1)||(lv_class>3)  %d", lv_class);
            continue;
        }
        
        p_item = &(dnp_map[dnp->map_index].ai_item.item[i]);
        ret = getAiAoValue(dnp,p_item,&lv_analog);
        if(ret==NORMAL_ERROR)
        {
            DNP_DEBUG("ret==NORMAL_ERROR");
            continue;
        }
        
        // 直接拿浮点数的差乘以factor，保证没有小数位
        // if(lv_analog-dnp->p_ai_map_rel[i].old_value < 0)
        // {
        //     DNP_DEBUG("lv_analog-dnp->p_ai_map_rel[i].old_value < 0");
        //     continue;
        // }

        telemeter_diff = fabs(lv_analog-dnp->p_ai_map_rel[i].old_value)*p_item->factor;

        if((i == 0) || (i == 1) || (i == 2))
        {
            // DNP_DEBUG("telemeter_diff = %f  dnp->p_ai_map_rel[i].deadband = %f", telemeter_diff, dnp->p_ai_map_rel[i].deadband);
        }
        
        // 超过阈值,则上送
        if(telemeter_diff>dnp->p_ai_map_rel[i].deadband)
        {   
                 
            lv_uns_item.type = UNS_AI_TYPE;
            lv_uns_item.index = i;
            lv_uns_item.class = lv_class;
            
            if(i == 0)
            {
                DNP_DEBUG("analog over >> [idx = %ld telemeter_diff = %f  val = %.3f  deadband = %.3f]", 
                            lv_uns_item.index, 
                            telemeter_diff, lv_analog,
                            dnp->p_ai_map_rel[i].deadband);
            }

            ret = AddOneUnsToList(dnp, &lv_uns_item);
            if(ret<0)
            {
                // DNP_DEBUG("DNP 缓存溢出\n");
                dnp->buffer_overflow = 1;
                return NORMAL_SUCCESS;
            }
            else
            {
                dnp->buffer_overflow = 0;    
                dnp->p_ai_map_rel[i].old_value = lv_analog;
                dnp->ai_chg_num++;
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
                // dnp->p_ai_map_rel[i].in_buffer = 1;
            }
        
        }
    }
    #endif
    return NORMAL_SUCCESS;
} 

//************************************
//   Function: addNodeToPresend
//      Input: DNP *dnp
//      Input: struct LBNODE *node
//     Output:
//     Return:
//Description: 将突发报文放到待发送链表中
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int addNodeToPresend(DNP *dnp, struct LBNODE *node)
{
    PRESEND_ITEM lv_presend_item;
    node->presend = 1;
    lv_presend_item.node = node;     
    addListBuf(dnp->sol_present_list_buf,&(lv_presend_item),0,0,sizeof(PRESEND_ITEM));    
    return NORMAL_SUCCESS;
}

//************************************
//   Function: delConfirmedNode
//      Input: DNP *dnp
//     Output:
//     Return:
//Description: 删除已确认过的SOE报文
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int delConfirmedNode(DNP *dnp)
{
    struct LBC* lbcp = dnp->sol_present_list_buf;
    PRESEND_ITEM lv_presend_item;
    struct LBNODE *node;
    UNS_ITEM soe_item;
    int dnp_index, i;    
    soe_sync_item   sync_soe; 

    for (i=0; i<3; i++)
    {
        dnp->class_in_buf[i] = 0;       
    }

    // DNP_DEBUG("Delect SOE Report");
            
    if(!lbcp->head) return NORMAL_SUCCESS;
    while(lbcp->head)
    {
        memcpy(&(lv_presend_item),lbcp->head->data,lbcp->head->size);
        node = lv_presend_item.node;
        node->presend = 0;
        if((node->class==1)&&(dnp->class1_num))
        {
            dnp->class1_num--;
        }
        else if((node->class==2)&&(dnp->class2_num))
        {
            dnp->class2_num--;
        }
        else if((node->class==3)&&(dnp->class3_num))
        {
            dnp->class3_num--;
        }
        
        if((node->type==UNS_SOE_TYPE)&&(dnp->bi_chg_num))
        {
            memcpy(&soe_item,node->data,node->size);
            memset(&sync_soe, 0, sizeof(sync_soe));
            strcpy(sync_soe.soe_name, soe_item.name);
            sync_soe.soe_index = soe_item.index;
            sync_soe.soe_sec = soe_item.new_time_val.tv_sec;
            sync_soe.soe_usec = soe_item.new_time_val.tv_usec;
            sync_soe.soe_val = soe_item.value;
            sync_soe.soe_kind = TI_SOE_COMFIRM;

            //缓存主站确认的SOE地址到内存 
            switch (soe_item.kind)
            {
            case 0:
            {
                //自检引用表
                dnp->last_dnp_selfsuperv_addr = soe_item.addr; break;
            }
            case 1:
            {
                //变位引用表
                dnp->last_dnp_binchg_addr = soe_item.addr; break;
            }
            case 2:
            {
                //跳闸引用表
                dnp->last_dnp_trip_addr = soe_item.addr; break;
            }
            default:
                break;
            }
            // DNP_DEBUG("sync soe >> name[%s] index[%u], sec[%u] usec[%u] soe_val[%u]",sync_soe.soe_name,
            //                                                                         sync_soe.soe_index,
            //                                                                         sync_soe.soe_sec,
            //                                                                         sync_soe.soe_usec,
            //                                                                         sync_soe.soe_val);    

            if(1)            //*pDnp30->dev_mode == 1                                                       
            {
                //只在主机模式下，才把上送过的SOE同步到备机
                sync_soe_to_standby(TI_SOE_COMFIRM, soe_item.kind, dnp->console_index, 1, sync_soe);
            }
            // dnpSyncEventToConsole(dnp);
            dnp->bi_chg_num--;
        }
        else if((node->type==UNS_AI_TYPE)&&(dnp->ai_chg_num))
        {
            memcpy(&soe_item,node->data,node->size);
            dnp_index = soe_item.index;  
            dnp->p_ai_map_rel[dnp_index].in_buffer = 0;
            dnp->ai_chg_num--;
        }
        delListBufByPtr(dnp->event_list_buf,node);          //从事件缓冲区删除已确认的事件记录
        delListBuf(lbcp);                                   //清空事件挂起链表
        dnp->buf_num = dnp->event_list_buf->buf_num;
        if (dnp->buf_num < dnp->buf_size)
            dnp->buffer_overflow = 0;
    }   
    DNP_DEBUG("Del Finish");
    return NORMAL_SUCCESS;
}

//************************************
//   Function: resetPresendNode
//      Input: DNP *dnp
//     Output:
//     Return:
//Description: 清掉sol_present_list_buf缓存，以及listbuf中的presend标志
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//************************************
int resetPresendNode(DNP *dnp)
{
    struct LBC* lbcp=dnp->sol_present_list_buf;
    PRESEND_ITEM lv_presend_item;    
    int i;
    
    for (i=0; i<3; i++)
    {
        dnp->class_in_buf[i] = 0;       
    }
        
    if(!lbcp->head) return NORMAL_SUCCESS;
    while(lbcp->head)
    {        
        memcpy(&(lv_presend_item),lbcp->head->data,lbcp->head->size);
        lv_presend_item.node->presend = 0;        
        delListBuf(lbcp);
    }   
    return NORMAL_SUCCESS;
}


int dnpSyncEventToConsole(DNP *dp)
{
    if(dp == NULL) return -1;
    int i;
    
    if (pDnp30->master_conn_mode != 1)
    {
        /* 单连接模式 */
        for ( i = 0; i < MAXCONSOLE; i++)
        {
            if(i == dp->console_index) continue;
            // TRACE_EXCEPTION_PRINT("console[%d] SYNC TO Console[%d] event addr",dp->console_index, i);

            *tcp_console[i].dnp->p_sram_dnp_binchg_addr = *dp->p_sram_dnp_binchg_addr;
            *tcp_console[i].dnp->p_sram_dnp_selfsuperv_addr = *dp->p_sram_dnp_selfsuperv_addr;
            *tcp_console[i].dnp->p_sram_dnp_trip_addr = *dp->p_sram_dnp_trip_addr;

            // *tcp_console[i].dnp->p_sram_dnp_binchg_addr = dp->last_dnp_binchg_addr;
            // *tcp_console[i].dnp->p_sram_dnp_selfsuperv_addr = dp->last_dnp_selfsuperv_addr;
            // *tcp_console[i].dnp->p_sram_dnp_trip_addr = dp->last_dnp_trip_addr;
        }
    }
}

//--------------------------------------------------------------------
//   Function: genrtDnpEventRpt
//      Input: DNP *dnp:
//     Output: void
//     Return: int: 0:报文发送完毕
//Description: 处理动作、自检、变位SOE报文
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//--------------------------------------------------------------------
int genrtUnsRptFromList(DNP *dnp)
{
    DNP_TIME lv_soe_time;
    Uint16  lv_data_offset,dnp_index,new_objhdr_offset,lv_do_num;
	Uint32  relative_time=0;
    struct timeval first_time_val;
    struct LBNODE *node;
    UNS_ITEM soe_item;
    int i,ret;
    Uint16 lv_event_num;
    Uint8 first_flag,lv_last_type,dnp_send_data[250];
    float lv_analog;
    int32 lv_analog_int;
    Uint32 const *lv_p_data;
    ITEM_INFO *p_item;
#if (ENABLE_SOE_SYNC == 1)
    soe_sync_item   sync_soe;
#endif

    for (i=0; i<3; i++)
    {
        dnp->class_in_buf[i] = 0;               //清空1、2、3类数据个数
    }
    
    first_time_val.tv_sec = 0;
    first_time_val.tv_usec = 0;

    new_objhdr_offset = 0;
    lv_do_num = 0;    
    lv_event_num = dnp->event_list_buf->buf_num;   

    if(lv_event_num==0)
        return 0;
    else if(lv_event_num>8)
        lv_event_num = 8;    
    
    lv_data_offset = 5;
    first_flag = 1;
    lv_last_type = UNS_NULL_TYPE;
    node = dnp->event_list_buf->head;   
    
    for(i=0;(i<lv_event_num)&&(node!=NULL);node=node->next)
    {    
        memcpy(&soe_item,node->data,node->size);        //获取数据
        dnp_index = soe_item.index;

        //判断非请响应是否使能
        // log_trace("node [class = %d unso = %d %d %d] \n", node->class, dnp->en_class1_unsol, dnp->en_class2_unsol, dnp->en_class3_unsol);
        
        if ( ((node->class==1) && (dnp->en_class1_unsol==0))                         
           ||((node->class==2) && (dnp->en_class2_unsol==0))
           ||((node->class==3) && (dnp->en_class3_unsol==0)))
        {
            continue;
        }
        
        if (node->type==UNS_SOE_TYPE)
        {
            if(lv_last_type==UNS_AI_TYPE)
            {
                break;
            }
            
            addNodeToPresend(dnp, node);
            
            lv_soe_time = dnpTimevalToMsTimeCal(soe_item.new_time_val);            
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (soe_item.value<< 7);
            if (0x02 == Obj2DefVarTable[dnp->obj2_def_var])
            {
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[0];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[1];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[2];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[3];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[4];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[5];
            }
            else if (0x03 == Obj2DefVarTable[dnp->obj2_def_var])
            {
                if(0==first_flag)
                {// 不是第一帧的是时候判断相对时间，超过相对时间，更新上次的计数器，重新放一个cto
                    relative_time = (soe_item.new_time_val.tv_sec-first_time_val.tv_sec)*1000
                                   +(soe_item.new_time_val.tv_usec-first_time_val.tv_usec)/1000;       
                    if(relative_time > 0xFFFF)
                    {
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = 0x02;
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = 0x03;
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+2] = 0x28;//Qualifier               
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+3] = lv_do_num&0xFF;
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+4] = (lv_do_num>>8)&0xFF;
                        lv_data_offset += 5;
                        // lv_data_offset -= 3; // lv_data_offset-3去掉本点的索引和值     
                        // lv_do_num = 0;
                    }
                }
                // 第一帧或者相对时间大于0xFFFF
                if ((first_flag)||(relative_time > 0xFFFF))
                {                       
                    lv_data_offset -= 8;
                    first_time_val = soe_item.new_time_val; // 重新开始CTO
                    relative_time = 0;
                    processCtoTime(dnp, lv_data_offset, first_time_val);
                    lv_do_num = 0;
                    
                    lv_data_offset += 10;
                    new_objhdr_offset = lv_data_offset;
                    lv_data_offset += 5;
                    
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF; // 本点的索引和值
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (soe_item.value<< 7);
                }        
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LSB(relative_time);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = MSB(relative_time);                    
            }
            else if (0x01 != Obj2DefVarTable[dnp->obj2_def_var])
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
                DNP_DEBUG("BI CHG不支持的数据对象0x%04X",Obj2DefVarTable[dnp->obj2_def_var]);
                return 0;
            }
            first_flag = 0;
            lv_do_num++;
            i++;
        }
        else if(node->type==UNS_AI_TYPE)
        {
            if(lv_last_type==UNS_SOE_TYPE)
            {
                break;
            }
            addNodeToPresend(dnp, node);  
            p_item = &(dnp_map[dnp->map_index].ai_item.item[dnp_index]);
            ret = getAiAoValue(dnp, p_item, &lv_analog);
            if(ret==NORMAL_ERROR)
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
                lv_analog = 0.0;
            }
            // dnp->p_ai_map_rel[dnp_index].in_buffer = 0;
            dnp->p_ai_map_rel[dnp_index].old_value = lv_analog;
            lv_analog_int = rint(lv_analog*p_item->factor);
            
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;    
            
            if (0x01 == Obj32DefVarTable[dnp->obj32_def_var])
            {          
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(lv_analog_int);
            }
            else if (0x02 == Obj32DefVarTable[dnp->obj32_def_var])
            {
                if (lv_analog_int < -32768)
                {
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;//标识位，如果无标识则会被覆盖
                    lv_analog_int = -32768;//最小值
                }
                else if (lv_analog_int > 32767)
                {
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;//标识位，如果无标识则会被覆盖
                    lv_analog_int = 32767;//最大值
                }
                
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
            }
            else if (0x05 == Obj32DefVarTable[dnp->obj32_def_var])
            {
                lv_p_data = (Uint32 const *)(&lv_analog);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(*lv_p_data);
            }
            else
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
                DNP_DEBUG("AI CHG不支持的数据对象0x%04X",Obj32DefVarTable[dnp->obj32_def_var]);
                return 0;
            }
            lv_do_num++;
            i++;
        }
        lv_last_type = node->type;
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)//不能溢出数据长度2048
        {
            break;
        }
        // 缓存中的各类变位的个数
        dnp->class_in_buf[node->class-1]++;
    }

    if (i == 0)
    {
        return 0;
    }
    dnp->ap_cur_len = 0;
    dnp->ap_len = lv_data_offset + 4; // 4表示ac、fc、iin_l、iin_h     

    if(lv_last_type==UNS_SOE_TYPE)
    {
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = 2;
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = Obj2DefVarTable[dnp->obj2_def_var];
    }
    else if(lv_last_type==UNS_AI_TYPE)
    {
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = 32;
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = Obj32DefVarTable[dnp->obj32_def_var];
    }
    else 
    {
        return 0;
    }
    dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+2] = 0x28;//Qualifier               
    dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+3] = lv_do_num&0xFF;
    dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+4] = (lv_do_num>>8)&0xFF;

    dnp->saved_ap_len = dnp->ap_len;
    dnpSendAppData(dnp, APP_UNSOLICITED_CODE);
    sendDataMakePacket(dnp, dnp->dnp_send_data.data, dnp_send_data);
    
    dnp->link_control = 0x44;
    
    // 串口要进行冲突检测,目前机制不起效果，封掉
    // if (dnp->port >= MAXCONSOLE)
    // {
        // collisionDetection(&uart[dnp->port-MAXCONSOLE]);
    // }
    sendDnpData(dnp, dnp_send_data, APP_UNSOLICITED_CODE);

    return i;
}

//--------------------------------------------------------------------
//   Function: resendDnpData
//      Input: DNP *dnp:
//     Output: void
//     Return: 
//Description: 将缓存中的数据重新发送出去，用于链路层确认超时
//    <AUTHOR>        <MODIFYTIME>            <REASON>
//  ZhouJIn      2014-06-30 13:45           create
//--------------------------------------------------------------------
int resendDnpData(DNP *dnp)
{    
    int lv_send_data_length = dnp->dnp_send_data_len_bk;
    char *send_buf = (char *)dnp->dnp_send_data_bk;
    
    if (dnp->port >= MAXCONSOLE)
    {
        write(uart[dnp->port-MAXCONSOLE].wr_fd,send_buf,lv_send_data_length);
        uart[dnp->port-MAXCONSOLE].send_frame_num++;
    }
    else
    {
        dnpAddL1ListBufWithCheck(dnp,send_buf,lv_send_data_length);
    }

    return NORMAL_SUCCESS;  
}

int printUnsolList(DNP *dnp)
{
    int i=0;
    struct LBNODE *node;
    UNS_ITEM soe_item;
    
    node = dnp->event_list_buf->head;
    DNP_DEBUG("num=%d,c1=%d,c2=%d,c3=%d,bi=%d,ai=%d\n",dnp->event_list_buf->buf_num,dnp->class1_num,dnp->class2_num,dnp->class3_num,dnp->bi_chg_num,dnp->ai_chg_num);
    for(i=0;i<(dnp->event_list_buf->buf_num)&&(node!=NULL);i++,node=node->next)
    {
        memcpy(&soe_item,node->data,node->size);
        DNP_DEBUG("%d,index:%ld,type:%d,class:%d\n",i,soe_item.index,node->type,node->class);
        
    }
    return 0;
}

int sendInitUnsResponse(DNP *dnp)
{
    Uint8  dnp_send_data[250]; // 传输层数据长度最大249+1
    dnp->link_control = 0x44;
    dnp->ap_cur_len = 0;
    dnp->ap_len = 4;   /*应用层长度最少有4个字节【控制域，功能吗，内部状态字】*/
    dnpSendAppData(dnp, APP_UNSOLICITED_CODE);
    sendDataMakePacket(dnp, dnp->dnp_send_data.data, dnp_send_data);    /*构造用户数据【传输层+应用层】*/
    // 串口要进行冲突检测,目前机制不起效果，封掉
    // if (dnp->port >= MAXCONSOLE)
    // {
        // collisionDetection(&uart[dnp->port-MAXCONSOLE]);
    // }
    sendDnpData(dnp, dnp_send_data, APP_UNSOLICITED_CODE);

    dnp->cur_state = APP_STATE_UNSOL_CON;   //转换为非请确认状态
    dnp->unsol_overtime_cnt = dnp->al_timeout*1000/TIMER_MS+1;
    return NORMAL_SUCCESS;
}

