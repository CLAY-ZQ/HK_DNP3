/**********************************************************************
* FileName:                    Dnp30Function.c
*
* Hardware:                    NR1101
*
* Description:                 DNPͨѶģ��
*
* Author:                      LiDewen, Nari-Relays
*
* History:                     Created at 2011.06.14
*
* Reference program:           
*
* Version:                     1.0
*
* Rev History:
*       <Author>        <Data>        <Version>        <Description>
*       LiDewen         2011/06/14       1.00             Created
*       LiDewen         2011/06/14       *.**             Modified
*
**********************************************************************/

#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <sys/ioctl.h>

#include "AppDnp.h"
#include "listbuf.h"
#include "Dnp30.h"
#include "AppDnp.h"
#include "uart.h"
#include "SockDnp.h"
#include "Dnp30Map.h"
#include "dnp_sync.h"
#include "log.h"
#include "dnputil.h"
#include "protocol_convert.h"

#define SET_TIME_COMM_TT        (_IO(40, 'h'))
#define SET_TIME_SET_AVG        (_IO(41, 'h'))

int genrtClassRptFromList(DNP *dnp, Uint8 class, Uint8 type);
void *externCmdCB(void* arg);

DNP app_dnp[COMM_CONNECT_MAX];  // ǰ����Ϊ���ڣ�������Ϊ����


DNP_SUPPORT_DO dnp_support_do[]=
{  
     //����,   ���ȼ�   ����������
    // {0x0000,  0x0F, processDevAttrObject},
    {0xffff,  0x01, processClassEvent}, // �̶����ڵ�һ��λ��

    {0x0100,  0x0F, processBinInObject},    //Binary Input—Any Variation
    {0x0101,  0x0F, processBinInObject},    //Binary Input—Packed format
    {0x0102,  0x0F, processBinInObject},    //Binary Input—With flags

    {0x0200,  0x01, processBinChgObject},   //Binary Input Event —Any Variation
    {0x0201,  0x01, processBinChgObject},   //Binary Input Event Without time
    {0x0202,  0x01, processBinChgObject},   //Binary Input Event Without absolute time
    {0x0203,  0x01, processBinChgObject},   //Binary Input Event Without relative time

    
    {0x0A00,  0x0F, processBinOutObject},    //Binary output - any variation
    {0x0A01,  0x0F, processBinOutObject},    //
    {0x0A02,  0x0F, processBinOutObject},    //Binary output - output state with flag

    // //obj = 20  counter
    // {0x1400, 0x0f, processCounterObject},   //Counter—Any Variation
    // {0x1401, 0x0f, processCounterObject},   //Counter—32-bit with flag
    // {0x1402, 0x0f, processCounterObject},   //Counter—16-bit with flag
    // {0x1405, 0x0f, processCounterObject},   //Counter—32-bit without flag
    // {0x1406, 0x0f, processCounterObject},   //Counter—16-bit without flag

    // //obj = 21  frozen counter 
    // {0x1500, 0x0f, processFrozenCounterObject}, //Frozen Counter—Any Variation
    // {0x1501, 0x0f, processFrozenCounterObject}, //Frozen Counter—32-bit with flag
    // {0x1502, 0x0f, processFrozenCounterObject}, //Frozen Counter—16-bit with flag
    // {0x1509, 0x0f, processFrozenCounterObject}, //Frozen Counter—32-bit without flag
    // {0x150a, 0x0f, processFrozenCounterObject}, //Frozen Counter—16-bit without flag

    // //obj = 22  counter event
    // {0x1500, 0x0f, processCounterEventObject}, //Counter Event—Any Variation
    // {0x1501, 0x0f, processCounterEventObject}, //Counter Event—32-bit with flag
    // {0x1502, 0x0f, processCounterEventObject}, //Counter Event—16-bit with flag 

    //obj = 30
    {0x1E00,  0x0F, processAnaInObject},     //Analog Input—Any Variation
    {0x1E01,  0x0F, processAnaInObject},     //Analog Input—32-bit with flag
    {0x1E02,  0x0F, processAnaInObject},     //Analog Input—16-bit with flag   
    {0x1E03,  0x0F, processAnaInObject},     //Analog Input—32-bit without flag
    {0x1E04,  0x0F, processAnaInObject},     //Analog Input—16-bit without flag
    {0x1E05,  0x0F, processAnaInObject},     //

    //obj = 32
    // {0x2000,  0x01, processAnaChgObject},    //Analog Input Event—Any Variation
    // {0x2001,  0x01, processAnaChgObject},    //Analog Input Event—32-bit without time
    // {0x2002,  0x01, processAnaChgObject},    //Analog Input Event—16-bit without time
    // {0x2005,  0x01, processAnaChgObject},    //
    //obj =  34
    {0x2200,  0x0F, processAnaDeadbandObject},    
    {0x2201,  0x0F, processAnaDeadbandObject},
    {0x2202,  0x0F, processAnaDeadbandObject},
    {0x2203,  0x0F, processAnaDeadbandObject},
    {0x2204,  0x0F, processAnaDeadbandObject},
    //obj = 40
    {0x2800,  0x0F, processAnaOutObject},   //Analog Output Status—Any Variation
    {0x2801,  0x0F, processAnaOutObject},   //
    {0x2802,  0x0F, processAnaOutObject},   //Analog Output Status—16-bit with flag
    {0x2803,  0x0F, processAnaOutObject},   //

    //obj = 50
    {0x3200,  0x0F, processTimeObject},     //
    {0x3201,  0x0F, processTimeObject},     //Time and Date—Absolute time

    {0x3C01,  0x0F, processClassZero},
    {0x3C02,  0x01, processClassOne},     
    {0x3C03,  0x01, processClassTwo},
    {0x3C04,  0x01, processClassThree},
    {0x5001,  0x0F, processIinObject}
};

// varΪ0ʱ��Ĭ�ϱ���
const Uint8 Obj1DefVarTable[]={1,2};
const Uint8 Obj2DefVarTable[]={1,2,3};
const Uint8 Obj10DefVarTable[]={1,2};
const Uint8 Obj20DefVarTable[]={1,2,5,6};
const Uint8 Obj22DefVarTable[]={1,2,5,6};
const Uint8 Obj30DefVarTable[]={1,2,3,4,5};
const Uint8 Obj32DefVarTable[]={1,2,5};
const Uint8 Obj40DefVarTable[]={1,2,3};
const Uint8 Obj52DefVarTable[] = {1,2};     


#define DNP_CLASS_ZERO_ELEMENT_NUM 4
Uint16 dnp_class_zero_element[DNP_CLASS_ZERO_ELEMENT_NUM];
#define DNP_CLASS_EVENT_ELEMENT_NUM 2
Uint16 dnp_class_event_element[DNP_CLASS_EVENT_ELEMENT_NUM];

#define MAX_DNP_REQ_DO (sizeof(dnp_support_do) / sizeof(DNP_SUPPORT_DO))//��֧�ֵĶ����ݵĸ���

VALUE setVALUE(ENUM_DT dt,VAL_8B *ptr)
{
    VALUE val;

    val.value.f_value = 0;

    switch(dt)
    {
    case DT_NULL:
        //DNP_DEBUG("NULL");
        break;
    case DT_BOOL:
        val.value.f_value = (double)(ptr->uc[0]);//DNP_DEBUG("%d",(INT8)(ptr->value.f_value));
        break;
    case DT_INT8:
        val.value.f_value = (double)(ptr->c[0]);//DNP_DEBUG("%d",(INT8)(ptr->value.f_value));
        break;
    case DT_UINT8:
        val.value.f_value = (double)(ptr->uc[0]);//DNP_DEBUG("%u",(UINT8)(ptr->value.f_value));
        break;
    case DT_INT16:
        val.value.f_value = (double)(ptr->s[0]);//DNP_DEBUG("%d",(INT16)(ptr->value.f_value));
        break;
    case DT_UINT16:
        val.value.f_value = (double)(ptr->us[0]);//DNP_DEBUG("%u",(UINT16)(ptr->value.f_value));
        break;
    case DT_INT32:
        val.value.f_value = (double)(ptr->i);//DNP_DEBUG("%d",(INT32)(ptr->value.f_value));
        break;
    case DT_UINT32:
        val.value.f_value = (double)(ptr->ui);//DNP_DEBUG("%u",(UINT32)(ptr->value.f_value));
        break;
    case DT_INT64:
        val.value.f_value = (double)(ptr->l);//DNP_DEBUG("%ld",(INT64)(ptr->value.f_value));
        break;
    case DT_UINT64:
        val.value.f_value = (double)(ptr->ul);//DNP_DEBUG("%lu",(UINT64)(ptr->value.f_value));
        break;
    case DT_HEX:
        val.value.f_value = (double)(ptr->us[0]);//DNP_DEBUG("0x%08x",(UINT64)(ptr->value.f_value));
        break;
    case DT_FLOAT32:
        val.value.f_value = (double)(ptr->f);//DNP_DEBUG("%f",(FLOAT32)(ptr->value.f_value));
        break;
    case DT_FLOAT64:
        val.value.f_value = (double)(ptr->d);//DNP_DEBUG("%f",(FLOAT64)(ptr->value.f_value));
        break;
    case DT_BLOB:
    case DT_IP_ADDR:
    case DT_MAC_ADDR:
    case DT_STRING:
        //DNP_DEBUG("%s",(ptr->value.s_value));
        break;
    }
    return val;
}

/**
 * @brief   ͨ��ң����������Ƿ񱻱���
*/
int has_remote_ctrl_bs(list *l, Uint16 index)
{
    int r = -1;

    listIter *Iter = listGetIterator(l, AL_START_HEAD);
    DNP_TELE_CHECK_STR *data;
    listNode *node;
    while ((node = listNext(Iter)))
    {
        data = (DNP_TELE_CHECK_STR *)node->value;
        if(data)
        {
            DNP_DEBUG("index1 = %d  index2 = %d", data->remote_ctrl_index, index);
            if(data->remote_ctrl_index == index)
            {
                r = 0; break;
            }
        }
    }
    return r;
}


//--------------------------------------------------------------------
//   Function: processDnpRecordTime
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; -1:�����쳣
//Description: ����Ӧ�ò㹦���룺��ʱ֮ǰ����ʱ����
// ModifyTime: 
//--------------------------------------------------------------------
int processDnpRecordTime(DNP *dnp)
{
    gettimeofday(&dnp->record_time_val,NULL);
    dnp->record_time_flag = 1;
    dnp->ap_len = 4;
    dnp->saved_ap_len = dnp->ap_len;
    return NORMAL_SUCCESS;
}

/**
 * @brief   ������ʱ���� ��ASDU_23��
 * @param   DNPʵ��
 * @return  �ɹ�����0��ʧ�ܷ���-1
*/
int processDnpDelayMeasure(DNP *dnp)
{
    Uint16 lv_time_delay_orig;
    Uint16 lv_time_delay_fine;
    struct timeval new_time_val;
	float rpt_keep_time;

    if (0x08 == dnp->dnp_rcv_data.length)
    {
        gettimeofday(&new_time_val,NULL);
	
        //计算出DNP的处理延迟
        lv_time_delay_orig = (new_time_val.tv_sec-dnp->dnp_enter_main_process_time.tv_sec)*1000
                        +(new_time_val.tv_usec-dnp->dnp_enter_main_process_time.tv_usec)/1000;

		if (dnp->port >= MAXCONSOLE)				
			rpt_keep_time = 1000*10 * dnp->dnp_rcv_data.length/uart[dnp->port-MAXCONSOLE].baudrate;	    //串口通道处理
		else
			rpt_keep_time = 0;
		
        lv_time_delay_fine = lv_time_delay_orig + DNP_TIME_DELAY_STABILE + rpt_keep_time;

        pDnp30->real_delay_meas = lv_time_delay_fine;
        writeOutVarVal((void*)&pDnp30->real_delay_meas);
        // printf("[F:%s L:%d] delayMeas[%u] \n", __FILE__, __LINE__, pDnp30->delayMeas);
        if(pDnp30->delayMeas > 0)
        {
            lv_time_delay_fine = pDnp30->delayMeas;
        }

        dnp->dnp_send_data.send_data.data_object[0] = 0x34;//Object             //0x3402
        dnp->dnp_send_data.send_data.data_object[1] = 0x02;//Variation
        dnp->dnp_send_data.send_data.data_object[2] = 0x07;//Qualifier          
        dnp->dnp_send_data.send_data.data_object[3] = 0x01;//Range              
        dnp->dnp_send_data.send_data.data_object[4] = lv_time_delay_fine&0xFF;          
        dnp->dnp_send_data.send_data.data_object[5] = (lv_time_delay_fine>>8)&0xFF;
        dnp->ap_len = 10;
        dnp->saved_ap_len = dnp->ap_len;        
        dnp->record_time_flag = 0;
    }
    else
    {
        DNP_DEBUG("APP_DELAY_MEASUREMENT_CODE,�����г���Ϊ0x%02X,��Ϊ8", dnp->dnp_rcv_data.length);
        return -1;
	}

    return NORMAL_SUCCESS;
}

/**
 * @brief   ����д ��ASDU_02��
 * @param   DNPʵ��
 * @return  ����0
*/
int processDnpWrite(DNP *dnp)
{
    Uint8  lv_app_count;
    Uint16 lv_data_object;

    lv_app_count = 0;

    lv_data_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
    				 | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );
    lv_app_count+=2;
    
    if(0x3201==lv_data_object)         
    {
    	processWriteTime(dnp);
    }
    else if(0x3203==lv_data_object)         
    {
    	processWriteRecordTime(dnp);
    }
    else if(0x5001==lv_data_object)     //write IIN
    {
    	processWriteIin(dnp);
    }
    else if(0x2200==(lv_data_object&0xff00))        
    {
    	processWriteDeadband(dnp);
    }
    else
    {
    	dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
    	DNP_DEBUG("Ŀǰ��֧��д���ݶ���0x%04X", lv_data_object);
    }
    
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processDnpConfirm
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; -1:�����쳣
//Description: ����Ӧ�ò㹦���룺ȷ��
// ModifyTime: 
//--------------------------------------------------------------------

/**
 * @brief   ��������ȷ�� (ASDU_0)
 * @param   DNPʵ��
 * @param   �ɹ�����0��ʧ�ܷ���-1
*/
int processDnpConfirm(DNP *dnp)
{
    if ((0x08 != dnp->dnp_rcv_data.length))
    {
        DNP_DEBUG("ȷ��֡�����г���Ϊ0x%02X������8", dnp->dnp_rcv_data.length);
        return -1;
    }

    processAllObjects(dnp);
    return NORMAL_SUCCESS;
}

/**
 * @brief  处理主站读请求
 * @param  
 * @return 成功返回0，失败返回-1
*/
int processDnpRead(DNP *dnp)
{
    Uint8  lv_app_length, lv_app_count;
    Uint8  lv_request_qualifier, lv_response_qualifier;
    Uint16 lv_range_start, lv_range_stop;
    Uint16 lv_data_object;
    Uint8  lv_do_search_index;
    Uint8  lv_respone_obj_header_lenth;
	
	dnp->class_flag[0] = 0;
	dnp->class_flag[1] = 0;
	dnp->class_flag[2] = 0;

    //判断接收数据长度是否小于9个字节，最短的一帧下行报文为10个字节
    if (dnp->dnp_rcv_data.length < (Uint8)9)
    {
    	DNP_DEBUG("The accepted data length is too short 0x%02X", dnp->dnp_rcv_data.length); 
    	return -1;
    }
   
    //遍历请求处理栈，清空标志位
    for (lv_do_search_index = 0; lv_do_search_index < MAX_DNP_REQ_DO; lv_do_search_index++)
    {
         dnp->dnp_req_do_stack[lv_do_search_index].request_flag = 0;
         dnp->dnp_req_do_stack[lv_do_search_index].end_flag = 0;
    }
    
    lv_app_length = dnp->dnp_rcv_data.length - 8;   //计算出用户数据长度【8字节是链路层头+传输层头+应用层头长度】
    lv_app_count = 0;
    while (lv_app_count < lv_app_length)
    {
        //获取数据对象
        lv_data_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
        					| (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );
        lv_app_count+=2;

        //用请求报文的数据对象在程序支持的数据对象数组中遍历
        for (lv_do_search_index = 1; lv_do_search_index < MAX_DNP_REQ_DO; lv_do_search_index++)
        {
            if ((dnp_support_do[lv_do_search_index].data_object==0)&&((lv_data_object&0xff00)==0)&&((lv_data_object&0xff)!=0))
            {
                break;
            }
            if (dnp_support_do[lv_do_search_index].data_object == lv_data_object)
            {
            	break;
            }
        }
        
        //没有找到可应用层功能码处理器
        if (lv_do_search_index == MAX_DNP_REQ_DO) 
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            DNP_DEBUG("数据对象不存在 %04X", lv_data_object);
            break;
        }
        
        //获取请求报文限定词
        lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];//qualifier

        //变程由一个8位起始索引和一个8位停止索引组成
        if	(0x00 == lv_request_qualifier)
        {
            lv_range_start = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            lv_range_stop = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            lv_range_stop++;
            lv_response_qualifier = 0x00;
            lv_respone_obj_header_lenth = 5; 
        }
        //变程由一个16位起始索引和一个16位停止索引组成
        else if (0x01 == lv_request_qualifier)  
        {
            lv_range_start = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
            					 | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_range_stop  =  ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
            					 | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_range_stop++;
            lv_response_qualifier = 0x01;
            lv_respone_obj_header_lenth = 7;
        }
        //没有变程，则是全范围数据
        else if (0x06 == lv_request_qualifier)
        {
            lv_range_start = 0;
            lv_range_stop  = 0xFFFF;			
            if (dnp_support_do[lv_do_search_index].priority == 0x01) // change event
            {
                lv_response_qualifier = 0x28;          
                lv_respone_obj_header_lenth = 5; 
            }
            else
            {
                lv_response_qualifier = 0x01;
                lv_respone_obj_header_lenth = 7; 
            }
        }
        //
        else if (0x07 == lv_request_qualifier)
        {
            lv_range_start = 0;
            lv_range_stop  = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            if (dnp_support_do[lv_do_search_index].priority == 0x01) // change event
            {
                lv_response_qualifier = 0x17;
            }
            else
            {
                lv_response_qualifier = 0x07;
            }
            lv_respone_obj_header_lenth = 4; 
        }
        
        else if (0x08 == lv_request_qualifier)
        {
            lv_range_start = 0;
            lv_range_stop = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
            				   | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) ); 
            lv_app_count+=2;
            if (dnp_support_do[lv_do_search_index].priority == 0x01) // change event
            {
                lv_response_qualifier = 0x28;
            }
            else
            {
                lv_response_qualifier = 0x08;
            }
            lv_respone_obj_header_lenth = 5; 
        }
        
        else			
        {
            DNP_DEBUG("װ��֧�ֵ�qualifier����:0x00��0x01��0x06��0x07��0x08,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            break;
        }
		
        
		if (0x06 == lv_request_qualifier)
		{
			if (lv_data_object == 0x3C02)
			{
				dnp->class_flag[0] = 1;     
			}
			else if (lv_data_object == 0x3C03)
			{
				dnp->class_flag[1] = 1;     
			}
			else if (lv_data_object == 0x3C04)
			{
				dnp->class_flag[2] = 1;    
			}
		}

        dnp->dnp_req_do_stack[lv_do_search_index].do_index = lv_range_start;
        dnp->dnp_req_do_stack[lv_do_search_index].range_stop  = lv_range_stop;
        dnp->dnp_req_do_stack[lv_do_search_index].response_obj_header_lenth = lv_respone_obj_header_lenth;
        dnp->dnp_req_do_stack[lv_do_search_index].request_qualifier = lv_request_qualifier;
        dnp->dnp_req_do_stack[lv_do_search_index].response_qualifier = lv_response_qualifier;
        dnp->dnp_req_do_stack[lv_do_search_index].real_priority = dnp_support_do[lv_do_search_index].priority;
        dnp->dnp_req_do_stack[lv_do_search_index].request_flag = 1;
        dnp->dnp_req_do_stack[lv_do_search_index].end_flag = 0;
    }
	
	if ((dnp->class_flag[0] == 1) && (dnp->class_flag[1] == 1) && (dnp->class_flag[2] == 1))
	{
		for (lv_do_search_index = 0; lv_do_search_index < MAX_DNP_REQ_DO; lv_do_search_index++)
        {
            if (dnp_support_do[lv_do_search_index].data_object == 0x3C02)
            {
            	dnp->dnp_req_do_stack[lv_do_search_index].request_flag = 0;
            }
            if (dnp_support_do[lv_do_search_index].data_object == 0x3C03)
            {
            	dnp->dnp_req_do_stack[lv_do_search_index].request_flag = 0;
            }
            if (dnp_support_do[lv_do_search_index].data_object == 0x3C04)
            {
            	dnp->dnp_req_do_stack[lv_do_search_index].request_flag = 0;
            }
        }
        //读取class1/class2/class3数据
        dnp->dnp_req_do_stack[0].do_index = 0;
        dnp->dnp_req_do_stack[0].range_stop  = 0xffff;
        dnp->dnp_req_do_stack[0].response_obj_header_lenth = 5;
        dnp->dnp_req_do_stack[0].request_qualifier = 0x06;
        dnp->dnp_req_do_stack[0].response_qualifier = 0x28;
        dnp->dnp_req_do_stack[0].real_priority = 1;
        dnp->dnp_req_do_stack[0].request_flag = 1;
        dnp->dnp_req_do_stack[0].end_flag = 0;
	}

    // dnpGetFun(dnp);
    processAllObjects(dnp);

    return NORMAL_SUCCESS;
}

/**
 * @brief   ��鶨ֵ�Ƿ���Ա��޸�
 * @param   ������
 * */  
int checkSettingReadonly(ITEM_INFO *p_item_info)
{
    SETTING *p_setting = &(p_item_info->setting_info);   
    if(p_setting == NULL)
    {
        DNP_DEBUG("setting_info is mull\n");
        return NORMAL_ERROR;
    }
    
    // Զ��Ͷ�����ź����Ӳ�������Ϊ0ʱ��Local��־
    if (pDnp30->p_remote_control_input != (Uint8 *)null_value)
    {
        getInVarVal((void *)pDnp30->p_remote_control_input);
        if (*pDnp30->p_remote_control_input == 0)
        {
            DNP_DEBUG("Remote control is 0\n");
            return NORMAL_ERROR;
        }
    }

     // Զ���޸Ķ�ֵ��ѹ�岻������Զ���޸�
    if ((p_setting->grp == pDnp30->remote_modify_set_info.grp)
     && (p_setting->inf == pDnp30->remote_modify_set_info.inf)
     && (pDnp30->remote_modify_set_info.grp!=0))
    {
        DNP_DEBUG("remote_modify_set cannot be modified\n");
        return NORMAL_ERROR;
    }            
    // Զ��ѹ����Ʋ�������Զ���޸�
    if ((p_setting->grp == pDnp30->remote_control_goose_info.grp)
          && (p_setting->inf == pDnp30->remote_control_goose_info.inf)
          && (pDnp30->remote_control_goose_info.grp!=0))
    {
        DNP_DEBUG("remote_control_goose cannot be modified\n");
        return NORMAL_ERROR;
    }
    // Զ��������������Զ���޸�
    if ((p_setting->grp == pDnp30->remote_control_setno_info.grp)
          && (p_setting->inf == pDnp30->remote_control_setno_info.inf)
          && (pDnp30->remote_control_setno_info.grp!=0))
    {
        DNP_DEBUG("remote_control_setno_info cannot be modified\n");
        return NORMAL_ERROR;
    }    
    
    // �޸ĵ�����ѹ�壬����Զ��������ѹ��û��Ͷ��
    if( (pDnp30->remote_control_vlink==0)
      &&(p_item_info->type==GRP_TYPE_ENABLE_VBI) )
    {
        DNP_DEBUG("remote_control_vlink is set to the zero\n");           
        return NORMAL_ERROR;
    }   

    // �޸ĵ��Ƕ�ֵ���߲���������Զ���޸Ķ�ֵû��Ͷ��
    if( (pDnp30->remote_modify_set==0)
      &&( (p_item_info->type==GRP_TYPE_SETTING)
        ||(p_item_info->type==GRP_TYPE_PARAMETER) ) )
    {
        DNP_DEBUG("remote_modify_set is set to the zero\n");          
        return NORMAL_ERROR;
    }        
    
    // �޸ĵ��Ƕ�ֵ���ţ�����Զ������û��Ͷ��
    if ((p_setting->grp == pDnp30->macro_section_info.grp)
         && (p_setting->inf == pDnp30->macro_section_info.inf)
         && (pDnp30->macro_section_info.grp!=0))
    {
        if ((0 == pDnp30->remote_control_setno)
         || (0 == pDnp30->remote_modify_set))
        {
            DNP_DEBUG("setting group cannot be modified, check remote_control_setno and remote_modify_set\n");
            return NORMAL_ERROR;
        }
    }
    return NORMAL_SUCCESS;
}

/**
 * @brief   遥控格式检查
 * @param   dnp对象
 * 
 */
int dnpCtrlFormatCheck(DNP *dnp,Uint8 index)
{
    Uint8 lv_request_qualifier, lv_control_code, lv_app_count=0, index_size;
    Uint16 lv_data_object;
    int16 lv_num,lv_index;
    DNP_TELE_CHECK_STR *p_tele_check;
    int j,local_value=0;
    DESCRIPTION *p_signal_desc;
    ITEM_INFO *p_item_info;
    SETTING *p_setting;
    UNION_4BYTE_VALUE union_4byte_value;
    Uint8 ac = dnp->dnp_rcv_data.rcv_data.struct_data.ac;   
    
    //对象
    lv_data_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
    					| (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );
    lv_app_count+=2;

    DNP_DEBUG(" << lv_data_object = %d >>", lv_data_object);

    //遥控
    if(lv_data_object==DNP_TELE_CTRL)
    {
        p_tele_check = &(dnp->telectrl_check);
    }
    //遥调
    else if( (lv_data_object==DNP_TELE_REGULATE01) || (lv_data_object==DNP_TELE_REGULATE02) || (lv_data_object==DNP_TELE_REGULATE03) )
    {
        p_tele_check = &(dnp->teleregulate_check);
    }
    else
    {
    	DNP_DEBUG("���ݶ���0x%04X��ң�ء�ң������0x0c01��0x2901��0x2902��0x2903", lv_data_object);
    	dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
    	return NORMAL_ERROR;
    }
    
    //遥控执行
    if (index == 1)        
    {
        if (p_tele_check->status != 1)
        {
            p_tele_check->status = 0;        

            DNP_DEBUG("<< p_tele_check->in_progress = %d  dnp->last_sel_sq = %d  now_sq = %d >>",p_tele_check->in_progress, 
                                                                                                 dnp->last_sel_sq,
                                                                                                 APP_SEQ(ac));

            if ((p_tele_check->in_progress == 0)
            /* || (APP_SEQ(ac) != ((dnp->last_sel_sq+1)%16)) */)
            {
                p_tele_check->status = 2;   
                p_tele_check->write_num[1] = 1;
                return NORMAL_ERROR;      
            }
        }
    }
    else                
    {
        
        dnp->last_sel_sq = APP_SEQ(ac); //
        p_tele_check->status = 0;
        DNP_DEBUG("<< dnp->last_sel_sq = %d >>", dnp->last_sel_sq);
    }
    
    lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    p_tele_check->request_qualifier[index] = lv_request_qualifier;     
    
    //请求限定词
    switch(lv_request_qualifier)
    {
        case 0x17:
            lv_num = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            lv_index = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            break;
        case 0x27:
            lv_num = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            lv_index = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                       | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            break;
        case 0x18:
            lv_num = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                     | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_index = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            break;
        case 0x28:
            lv_num = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                     | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_index = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                       | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            break;
        default:
    		DNP_DEBUG("װ��֧�ֵ�qualifier����:0x17��0x27��0x18��0x28,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
    		dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            p_tele_check->status = 4;  
    		return NORMAL_ERROR;
    }
    lv_index -= dnp->do_start_seq;      //为了适配香港RTU现场,点号从+1000开始

    if ((lv_request_qualifier&0x10)==0x10)
            index_size = 1;
        else
            index_size = 2;            
    
    //遥控
    if(p_tele_check == &(dnp->telectrl_check))      
    {
        if((lv_index>=dnp_map[dnp->map_index].bo_item.num) || (lv_index < 0))       
        {
            DNP_DEBUG("ң�ض�������=%d,���ڵ����ܸ���%d",lv_index,dnp_map[dnp->map_index].bo_item.num);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            p_tele_check->status = 4;  
            return NORMAL_ERROR;
        }
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[lv_index]);        

        p_tele_check->control_code[index] = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];     
        p_tele_check->count[index] = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];


        p_tele_check->on_time[index] = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+2]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+3]<<8) );
        lv_app_count+=4;
        p_tele_check->off_time[index] =  (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+2]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+3]<<8) );
        lv_app_count+=4;
        
        p_tele_check->app_size = 11 + index_size;
//        p_tele_check->status = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    }
    else        //遥调
    {    
        if(lv_index>=dnp_map[dnp->map_index].ao_item.num)
        {
            DNP_DEBUG("lv_index=%d  ao_item_num [%d]",lv_index,dnp_map[dnp->map_index].ao_item.num);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            p_tele_check->status = 4;  
            return NORMAL_ERROR;
        }
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[lv_index]);
        if(lv_data_object==DNP_TELE_REGULATE01)     
        {
            local_value = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+2]<<8)
                           | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+3]<<8) );
            lv_app_count+=4;
            if (p_item_info->factor)        
            {
                p_tele_check->recv_gid[index].f_value = local_value/p_item_info->factor;
            }
            p_tele_check->app_size = 5 + index_size;
        }
        else if(lv_data_object==DNP_TELE_REGULATE02)    //ң������2
        {
            local_value = (  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]
                             | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            p_tele_check->recv_gid[index].f_value = local_value/p_item_info->factor;
            p_tele_check->app_size = 3 + index_size;
        }
        else
        {
            union_4byte_value.i = 0;
            for(j=0;j<4;j++)
                union_4byte_value.i |= (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+j]<<(j*8));
            p_tele_check->recv_gid[index].f_value = union_4byte_value.f;
            p_tele_check->app_size = 5 + index_size;
        }
    }
    
    if(p_item_info->valid==0)
    {
        DNP_DEBUG("is valid");
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        p_tele_check->status = 4; // TOO_MANY_OBJS
        return NORMAL_ERROR;    
    }    
    
    DNP_DEBUG(" << lv_num = %d >>", lv_num);

    p_tele_check->write_num[index] = lv_num;
    // p_tele_check->write_num[1] = lv_num;

    if(lv_num!=1)
    {
        DNP_DEBUG("ң�ء�ң���������=%d,������1", lv_num);
        // dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        p_tele_check->status = 8; // TOO_MANY_OBJS
        // return NORMAL_ERROR;
    }
    
    if(p_tele_check == &(dnp->telectrl_check)) // ң��
    {            
        lv_control_code = p_tele_check->control_code[index];   
        if(p_item_info->type==GRP_TYPE_TELECTRL) // ����
        {
            // YKYTͶ�����ź����Ӳ�������Ϊ0ʱ��Local��־
            if (pDnp30->p_dsp_ykyt_input != (Uint8 *)null_value)            //�ж�ң��ң���Ƿ�Ͷ��
            {
                getInVarVal((void *)pDnp30->p_dsp_ykyt_input);
                if (*pDnp30->p_dsp_ykyt_input == 0)
                {
                    DNP_DEBUG("Remote control is set to the disabled mode\n");
                    dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;
                    p_tele_check->status = 7; // LOCAL
                    return NORMAL_ERROR;
                }
            }
            if((lv_control_code==0x03)||(lv_control_code==0x41))
            {
                p_tele_check->recv_gid[index].c_value = 2;      
            }
            else if((lv_control_code==0x04)||(lv_control_code==0x81))  
            {            
                p_tele_check->recv_gid[index].c_value = 1;      
            }
            else if (index == 0)
            {
                DNP_DEBUG("ң�ض���control_code=%d,��Ч", p_tele_check->control_code[index]);
                p_tele_check->status = 4; // NOT_SUPPORTED
                dnp->set_write_num = 0;
                return NORMAL_ERROR;
            }
            else
            {
                p_tele_check->recv_gid[1].c_value = p_tele_check->recv_gid[0].c_value;
            }
        }
        else if(p_item_info->type==GRP_TYPE_ENABLE_VBI)// ��ѹ��
        {
            // �����޸�
            if(NORMAL_ERROR==checkSettingReadonly(p_item_info))
            {
                dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;     
                p_tele_check->status = 7; // LOCAL        
                return NORMAL_ERROR;
            }
            p_signal_desc = p_item_info->p_signal_desc;    
            p_setting = &(p_item_info->setting_info);  
            dnp->set_write_str[dnp->set_write_num].set_write_group = p_setting->grp;
            dnp->set_write_str[dnp->set_write_num].set_write_index = p_setting->inf;
            dnp->set_write_str[dnp->set_write_num].set_write_section = 1;
            dnp->set_write_str[dnp->set_write_num].set_write_value.type = p_signal_desc->type;
            if((lv_control_code==0x03)||(lv_control_code==0x41))
            {
                dnp->set_write_str[dnp->set_write_num].set_write_value.value.f_value = 1;
            }
            else if((lv_control_code==0x04)||(lv_control_code==0x81))  
            {            
                dnp->set_write_str[dnp->set_write_num].set_write_value.value.f_value = 0;
            }
            else
            {
                DNP_DEBUG("ң�ض���control_code=%d,��Ч", p_tele_check->control_code[index]);
                p_tele_check->status = 4; // NOT_SUPPORTED
                dnp->set_write_num = 0;
                return NORMAL_ERROR;
            }
            // DNP_DEBUG("f_value=%f\n",dnp->set_write_str[dnp->set_write_num].set_write_value.value.f_value);
            if((dnp->set_write_num+1)<GS_WRITE_NUM_MAX) dnp->set_write_num++;
        }
        else if(p_item_info->type==GRP_TYPE_EXTEND)//扩展命令
        {
        }
        else if(p_item_info->type == GRP_TYPE_FORWARD)  //转发命令类型
        {

        }
        else
        {
            DNP_DEBUG("��֧��ң�ض���type:%s", getTypeStr(p_item_info->type));
            p_tele_check->status = 4; // NOT_SUPPORTED     
            return NORMAL_ERROR;
        }
                
        //ң�ش�������Ϊ1
        if(p_tele_check->count[index]!=1)
        {
        	DNP_DEBUG("ң�ش���=%d,������1", p_tele_check->count[index]);
            p_tele_check->status = 4; // NOT_SUPPORTED
            dnp->set_write_num = 0;
        }
    }
    else // ң��
    {
        if(p_item_info->type==GRP_TYPE_TELEREGULATE)
        {        
            if (pDnp30->p_dsp_ykyt_input != (Uint8 *)null_value)
            {
                getInVarVal((void *)pDnp30->p_dsp_ykyt_input);
                if (*pDnp30->p_dsp_ykyt_input == 0)
                {
                    DNP_DEBUG("Remote control is set to the disabled mode\n");
                    dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;
                    p_tele_check->status = 7; // LOCAL
                    return NORMAL_ERROR;
                }
            }
        }
        else if((p_item_info->type==GRP_TYPE_ENABLE_VBI)
              ||(p_item_info->type==GRP_TYPE_PARAMETER)
              ||(p_item_info->type==GRP_TYPE_SETTING))
        {            
            // ����������ѹ�岻���޸�
            if(NORMAL_ERROR==checkSettingReadonly(p_item_info))
            {                
                dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;    
                p_tele_check->status = 7; // LOCAL         
                return NORMAL_ERROR;
            }
            p_signal_desc = p_item_info->p_signal_desc;    
            p_setting = &(p_item_info->setting_info);  

            DNP_DEBUG("dnp->set_write_num = %d", dnp->set_write_num);

            dnp->set_write_str[dnp->set_write_num].set_write_group = p_setting->grp;
            dnp->set_write_str[dnp->set_write_num].set_write_index = p_setting->inf;
            if(pDnp30->sys_to_app.p_settinggrps->group[p_setting->grp].section_num > 1)
                dnp->set_write_str[dnp->set_write_num].set_write_section = pDnp30->sys_to_app.p_settinggrps->current_section;
            else
                dnp->set_write_str[dnp->set_write_num].set_write_section = 1;

            dnp->set_write_str[dnp->set_write_num].set_write_value.type = p_signal_desc->type;
            dnp->set_write_str[dnp->set_write_num].set_write_value.value.f_value = p_tele_check->recv_gid[index].f_value;// �ֺ��෴��˫����
            if((dnp->set_write_num+1)<GS_WRITE_NUM_MAX) dnp->set_write_num++;
        }
        else if(p_item_info->type == GRP_TYPE_FORWARD)
        {
            ;
        }
        else
        {
            DNP_DEBUG("��֧��ң������type:%s", getTypeStr(p_item_info->type));
            p_tele_check->status = 4; // NOT_SUPPORTED     
            return NORMAL_ERROR;  
        }
    }
    
    p_tele_check->dnp_index[index] = lv_index;
    p_tele_check->write_node[index] = ( dnp->dnp_rcv_data.rcv_data.struct_data.src_addr_l
                                        | (dnp->dnp_rcv_data.rcv_data.struct_data.src_addr_h<<8) );

    return NORMAL_SUCCESS;
}

/**
 * @brief   ��������ѡ��
 * @param   DNPʵ��
 * @return  �ɹ����� NORMAL_SUCCESS  ʧ�ܷ��� NORMAL_ERROR
*/
int processDnpSelect(DNP *dnp)
{
    int  i,time_out;
    COMM2LOGIC comm2logic;
    Uint8 local_cmd;
    DNP_TELE_CHECK_STR *p_tele_check;
    ITEM_INFO *p_item_info;
    int add_cause = 0;
    time_t ykyt_start_time;
    LOGIC2COMM *rx_ptr;    
    char update_flag;
    Uint8 lv_status, obj_num=1;

    DNP_DEBUG("<< Remote Ctrl Select >>");

    dnp->ap_len = dnp->dnp_rcv_data.length - 4;
    dnp->saved_ap_len = dnp->ap_len;
    for (i=0; i<dnp->ap_len-4; i++)
    {
        dnp->dnp_send_data.send_data.data_object[i] = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[i];
    }

    if (dnpCtrlFormatCheck(dnp,0) == NORMAL_ERROR)      
    {
        DNP_DEBUG("<< dnpCtrlFormatCheck error >>");
        dnp->set_write_num = 0;
        if(dnp->telectrl_check.write_num[0])
        {
            lv_status = dnp->telectrl_check.status;
            memset(&(dnp->telectrl_check),0,sizeof(DNP_TELE_CHECK_STR));
        }
        else if(dnp->teleregulate_check.write_num[0])
        {
            lv_status = dnp->teleregulate_check.status;
            memset(&(dnp->teleregulate_check),0,sizeof(DNP_TELE_CHECK_STR));
        }   
        else       
        {
            lv_status = 0x04;
        }    
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
        return NORMAL_SUCCESS;
    }
    
    DNP_DEBUG("<< YK Check Finish  telectrl_check.write_num[0] = %d telectrl_check.in_progress = %d >>", dnp->telectrl_check.write_num[0],
                                                                                                         dnp->telectrl_check.in_progress);
    if(dnp->telectrl_check.write_num[0]&&(dnp->telectrl_check.in_progress==0))      
    {
        p_tele_check = &(dnp->telectrl_check);
        if(pDnp30->ctrl_bs_mode == 1)            //signal BS
        {
            if(has_remote_ctrl_bs(dnp->bs_remote_ctrl_list, dnp->telectrl_check.dnp_index[0] + 1) == 0)
            {
                lv_status = 5;
                dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
                return NORMAL_SUCCESS;
            }
        } 
        else if (pDnp30->ctrl_bs_mode == 2) 
        {  //global BS
            if(dnp->bs_remote_ctrl_list->len > 0)
            {
                lv_status = 5;
                dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
                return NORMAL_SUCCESS;
            }
        }
    }
    else if(dnp->teleregulate_check.write_num[0]&&(dnp->teleregulate_check.in_progress==0)) 
    {
        p_tele_check = &(dnp->teleregulate_check);
    }
    else
    {
        DNP_DEBUG("<< YK Cancel >>");

        comm2logic.type = CANCEL;
        if(dnp->telectrl_check.write_num[0]&&(dnp->telectrl_check.in_progress==1))
        {
            p_tele_check = &(dnp->telectrl_check);
            sendDigitalOrder(&comm2logic);            
        }
        else if(dnp->teleregulate_check.write_num[0]&&(dnp->teleregulate_check.in_progress==1))
        {
            sendAnalogOrder(&comm2logic);
            p_tele_check = &(dnp->teleregulate_check);            
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            return NORMAL_ERROR;            
        }
    }

    // if(pDnp30->ctrl_bs_mode == 1)            //signal BS
    // {
    //     if(has_remote_ctrl_bs(dnp->bs_remote_ctrl_list, dnp->telectrl_check.dnp_index[0]) == 0)
    //     {
    //         lv_status = 4;
    //         dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
    //         return NORMAL_SUCCESS;
    //     }
    // } else if (pDnp30->ctrl_bs_mode == 2) {  //global BS
    //     if(dnp->bs_remote_ctrl_list->len > 0)
    //     {
    //         lv_status = 4;
    //         dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
    //         return NORMAL_SUCCESS;
    //     }
    // }

    DNP_DEBUG("<< p_tele_check->status = %d >>", p_tele_check->status);

    if (p_tele_check->status == 8)
    {
        obj_num = p_tele_check->write_num[0];       
    }
    else if(p_tele_check->status)
    {  
        memset(p_tele_check,0,sizeof(DNP_TELE_CHECK_STR));
        return NORMAL_SUCCESS;
    }    
    
    lv_status = 0;
    p_tele_check->overtime_cnt = dnp->select_operate_timeout*1000/TIMER_MS;  
    p_tele_check->in_progress = 1;

    DNP_DEBUG("<< p_tele_check->overtime_cnt = %ld p_tele_check->in_progress = %d >>", p_tele_check->overtime_cnt,
                                                                                      p_tele_check->in_progress);
    
    if(p_tele_check==&(dnp->telectrl_check))
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[p_tele_check->dnp_index[0]]);       
    else        
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[p_tele_check->dnp_index[0]]);      

    DNP_DEBUG("info type = %d \n", p_item_info->type);
    
    if(((p_tele_check==&(dnp->telectrl_check))&&(p_item_info->type==GRP_TYPE_TELECTRL))
       ||((p_tele_check==&(dnp->teleregulate_check))&&(p_item_info->type==GRP_TYPE_TELEREGULATE)))
    {
        DNP_DEBUG("<< YK Select Ready >>");

        if(p_tele_check==&(dnp->telectrl_check))
        {
            local_cmd = p_tele_check->recv_gid[0].c_value; 
        }
        else
        {
            local_cmd = 0x04;    
        }

        DNP_DEBUG("<< YK Index = %d >>",p_tele_check->dnp_index[0]);

        rx_ptr = p_item_info->p_logic2comm;    
        comm2logic.link_addr = (Uint32)rx_ptr;
        comm2logic.console_id = p_tele_check->write_node[0];
        comm2logic.comm_id = DNP_COMM_ID;
        comm2logic.type = SELECT;
        comm2logic.cmd = local_cmd;
        comm2logic.control_location = GWS_LOC;
        comm2logic.control_value = p_tele_check->recv_gid[0].f_value;
        update_flag = rx_ptr->update_flag; 


        DNP_DEBUG("<< comm2logic.console_id = %d comm2logic.comm_id = %d comm2logic.type = %d comm2logic.cmd = %d comm2logic.control_location = %d, comm2logic.control_valu = %f",
            comm2logic.console_id,
            comm2logic.comm_id,
            comm2logic.type,
            comm2logic.cmd,
            comm2logic.control_location,
            comm2logic.control_value
        );


#ifdef ENABLE_LOG
        log_trace("RemoteCtrl Select >>  index: %d cmd: %d ", p_tele_check->dnp_index[0], local_cmd);
#endif

        if(p_tele_check==&(dnp->telectrl_check))
        {
            DNP_DEBUG(" << Exec YK >>");
            sendDigitalOrder(&comm2logic);
        }
        else
        {
            DNP_DEBUG(" << Exec YT >>");
            sendAnalogOrder(&comm2logic); 
        }
        /* check oper cause*/
        time_out = 30;
        ykyt_start_time = time(NULL);
        while(1)
        {
            // fdSelect();
            if(update_flag != rx_ptr->update_flag)
            {
                add_cause = rx_ptr->add_cause;
                break;
            }
            else if(time(NULL) - ykyt_start_time >= time_out)     
            {
                DNP_DEBUG("Wait for operation return timeout!\n");
                break;
            }
            usleep(100000);
        }

        /* oper failed*/
        if(add_cause != 255)
        {
            DNP_DEBUG("oper failed");
            lv_status = 4;
            memset(p_tele_check,0,sizeof(DNP_TELE_CHECK_STR));
        }            
    }
    
    for (i=0; i<obj_num-1; i++)
    {
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1-i*p_tele_check->app_size] = 8;
    }
    dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1-(obj_num-1)*p_tele_check->app_size] = lv_status;
    
    DNP_DEBUG("YK Select Finish");
    return NORMAL_SUCCESS;
}


int processDnpOperate(DNP *dnp)
{
    int i,time_out,error_flag=0,set_modified=0;
    COMM2LOGIC comm2logic;
    Uint8 local_cmd, type;
    DNP_TELE_CHECK_STR *p_tele_check;
    VALUE* p_local_setting_value;
    ITEM_INFO *p_item_info;
    int add_cause = 0;
    time_t ykyt_start_time;
    LOGIC2COMM *rx_ptr;    
    char update_flag;
    int extern_index;
    char *p_pos;
    Uint8 lv_status,obj_num=1;

    DNP_DEBUG("<< EXEC >>");
    
    dnp->ap_len = dnp->dnp_rcv_data.length - 4;
    dnp->saved_ap_len = dnp->ap_len;
    for(i=0;i<dnp->ap_len-4;i++)
    {
        dnp->dnp_send_data.send_data.data_object[i] = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[i];
    }
    
    if (dnpCtrlFormatCheck(dnp,1) == NORMAL_ERROR)
    {
        DNP_DEBUG("<< dnpCtrlFormatCheck error >>");

        if(dnp->telectrl_check.write_num[1])
        {
            lv_status = dnp->telectrl_check.status;
            memset(&(dnp->telectrl_check),0,sizeof(DNP_TELE_CHECK_STR));
        }
        else if(dnp->teleregulate_check.write_num[1])
        {
            lv_status = dnp->teleregulate_check.status;
            memset(&(dnp->teleregulate_check),0,sizeof(DNP_TELE_CHECK_STR));
        } 
        else       
        {
            lv_status = 0x04;
        }  
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;

        return NORMAL_SUCCESS;
    }

    DNP_DEBUG("<< YK Operate Check Pass >>");
    
    if(dnp->telectrl_check.write_num[1])
    {
        p_tele_check = &(dnp->telectrl_check);
    }
    else if(dnp->teleregulate_check.write_num[1])
    {
        p_tele_check = &(dnp->teleregulate_check);
    }
    else
    {
        DNP_DEBUG("dnp->telectrl_check.write_num[1]==0");
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;

        return NORMAL_SUCCESS;
    }
    

    if (p_tele_check->status == 8)
    {
        obj_num = p_tele_check->write_num[0];
        p_tele_check->status = 0;
    }
    else if (p_tele_check->status)
    {
        error_flag = 1;
    }

    else if( (dnp->telectrl_check.write_num[1]&&(dnp->telectrl_check.in_progress==0))
     || (dnp->teleregulate_check.write_num[1]&&(dnp->teleregulate_check.in_progress==0))
     || (p_tele_check->write_num[1]!=p_tele_check->write_num[0])
     || (p_tele_check->dnp_index[1]!=p_tele_check->dnp_index[0])
     || (p_tele_check->write_node[1]!=p_tele_check->write_node[0])
     || (p_tele_check->request_qualifier[1]!=p_tele_check->request_qualifier[0])
     || ((p_tele_check==&(dnp->teleregulate_check))&&(p_tele_check->recv_gid[1].f_value!=p_tele_check->recv_gid[0].f_value))
     || (  (p_tele_check==&(dnp->telectrl_check))
        && (  (p_tele_check->control_code[1]!=p_tele_check->control_code[0])
           || (p_tele_check->count[1]!=p_tele_check->count[0])
           || (p_tele_check->on_time[1]!=p_tele_check->on_time[0])
           || (p_tele_check->off_time[1]!=p_tele_check->off_time[0]) )) )
    {
        DNP_DEBUG("No previous matching select message, tele_check.write_num[0]=%d, [1]=%d, in_progress=%d"
                   ,p_tele_check->write_num[0],p_tele_check->write_num[1],p_tele_check->in_progress);
        error_flag = 1;
        p_tele_check->status = 2;
    }   
    
    if(p_tele_check==&(dnp->telectrl_check))
    {
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[p_tele_check->dnp_index[0]]);
    }
    else
    {
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[p_tele_check->dnp_index[0]]);
    }
    
    type = p_item_info->type;
    
    if(  ((p_tele_check==&(dnp->telectrl_check))&&(type==GRP_TYPE_TELECTRL))
       ||((p_tele_check==&(dnp->teleregulate_check))&&(type==GRP_TYPE_TELEREGULATE)) )
    {
        DNP_DEBUG("<< YK oprater >>");

        if(p_tele_check==&(dnp->telectrl_check))
        {
            local_cmd = p_tele_check->recv_gid[1].c_value; 
        }
        else
        {
            local_cmd = 0x04;    
        }

        DNP_DEBUG("<< YK Index = %d >>",p_tele_check->dnp_index[1]);
        rx_ptr = p_item_info->p_logic2comm;    
        comm2logic.link_addr = (Uint32)rx_ptr;
        comm2logic.console_id = p_tele_check->write_node[1];
        comm2logic.comm_id = DNP_COMM_ID;
        if (error_flag)
        {
            comm2logic.type = CANCEL; 
        }           
        else    
            comm2logic.type = OPERATE;
        comm2logic.cmd = local_cmd;
        comm2logic.control_location = GWS_LOC;
        comm2logic.control_value = p_tele_check->recv_gid[1].f_value;
        update_flag = rx_ptr->update_flag; 

#ifdef ENABLE_LOG
        log_trace("RemoteCtrl Opration >>  index: %d cmd: %d ", p_tele_check->dnp_index[1], local_cmd);
#endif

        if(p_tele_check==&(dnp->telectrl_check))
        {
            DNP_DEBUG("<< Send YK Operate >>");
                //add node
            DNP_DEBUG("ctrl_bs_mode = %d", pDnp30->ctrl_bs_mode);

            if((pDnp30->ctrl_bs_mode > 0) && (pDnp30->ctrl_bs_mode <= 2))
            {
                DNP_TELE_CHECK_STR *node = (DNP_TELE_CHECK_STR *)calloc(1, sizeof(DNP_TELE_CHECK_STR));
                memcpy(node, p_tele_check, sizeof(DNP_TELE_CHECK_STR));
                // if(p_tele_check->off_time[0] <= p_tele_check->on_time[0])
                // {
                //     node->bs_overtime_cnt = pDnp30->ctrl_bs_timeout * 1000 / TIMER_MS;          //��ֵ��ʽ
                // }
                // else
                // {
                //     node->bs_overtime_cnt = (p_tele_check->off_time[0] - p_tele_check->on_time[0]) * 1000 / TIMER_MS;     //��ң�ر��Ļ�ʱ��
                // }
                DNP_DEBUG("On Timer = %d", p_tele_check->on_time[1]);
                node->bs_overtime_cnt = p_tele_check->on_time[1] / TIMER_MS + 1;
                node->remote_ctrl_index = p_tele_check->dnp_index[1] + 1;

                DNP_DEBUG("ctrl bs time cnt = %d", node->bs_overtime_cnt);
                pDnp30->to_dsp_bs_timeout = 0;
                pDnp30->to_dsp_bs_timeout =  p_tele_check->on_time[1] & 0xffff;                     /**< 脉冲保持时间 */
                pDnp30->to_dsp_bs_timeout |= (p_tele_check->dnp_index[1] & 0xff) << 16;             /**< 遥控索引 */
                pDnp30->to_dsp_bs_timeout |= ((pDnp30->ctrl_bs_mode) & 0xff) << 24;                 /**< 遥控模式 */

                DNP_DEBUG("to dsp bs timeout = %d  ctrl_index = %d  dev_mode = %d ", pDnp30->to_dsp_bs_timeout & 0xffff, 
                                                                                    (pDnp30->to_dsp_bs_timeout >> 16) & 0xff,
                                                                                    (pDnp30->to_dsp_bs_timeout >> 24) & 0xff);
                DNP_DEBUG("to_dsp_bs_timeout = %d", pDnp30->to_dsp_bs_timeout);

                pDnp30->to_dsp_do_val = ((p_tele_check->dnp_index[1]*2+(p_tele_check->recv_gid[1].c_value)) & 0xff);

                writeOutVarVal((void *) &pDnp30->to_dsp_bs_timeout);
                writeOutVarVal((void *) &pDnp30->to_dsp_do_val);

                listAddNodeTail(dnp->bs_remote_ctrl_list, node);
            }
            usleep(100000);
            sendDigitalOrder(&comm2logic);
            // if(pDnp30->ctrl_bs_mode == 0)       //�ޱ���ң��
            // {
            //     sendDigitalOrder(&comm2logic);
            //     time_out = 30;
            // }
            // else        //����ң��
            // {
            //     DNP_TELE_CHECK_STR *node = (DNP_TELE_CHECK_STR *)calloc(1, sizeof(DNP_TELE_CHECK_STR));
            //     memcpy(node, p_tele_check, sizeof(DNP_TELE_CHECK_STR));
            //     //�趨ң�ر�����ʱʱ��
            //     // if(p_tele_check->off_time[0] <= p_tele_check->on_time[0])
            //     // {
            //     //     node->bs_overtime_cnt = pDnp30->ctrl_bs_timeout * 1000 / TIMER_MS;          //��ֵ��ʽ
            //     // }
            //     // else
            //     // {
            //     //     node->bs_overtime_cnt = (p_tele_check->off_time[0] - p_tele_check->on_time[0]) * 1000 / TIMER_MS;     //��ң�ر��Ļ�ʱ��
            //     // }
            //     DNP_DEBUG("On Timer = %d", p_tele_check->on_time[0]);
            //     node->bs_overtime_cnt = p_tele_check->on_time[0] / TIMER_MS + 1;
            //     node->remote_ctrl_index = p_tele_check->dnp_index[1];

            //     DNP_DEBUG("ctrl bs time cnt = %d", node->bs_overtime_cnt);
            //     pDnp30->to_dsp_bs_timeout = p_tele_check->on_time[0] & 0xffff;
            //     pDnp30->to_dsp_bs_timeout |= (p_tele_check->dnp_index[1] & 0xff) << 16;
            //     pDnp30->to_dsp_bs_timeout |= ((*pDnp30->dev_mode) & 0xff) << 24;

            //     DNP_DEBUG("to dsp bs timeout = %d  ctrl_index = %d  dev_mode = %d ", pDnp30->to_dsp_bs_timeout & 0xffff, 
            //                                                                         (pDnp30->to_dsp_bs_timeout >> 16) & 0xff,
            //                                                                         (pDnp30->to_dsp_bs_timeout >> 24) & 0xff);
            //     DNP_DEBUG("to_dsp_bs_timeout = %d", pDnp30->to_dsp_bs_timeout);
                
            //     writeOutVarVal((void *)&pDnp30->to_dsp_bs_timeout); //���ʵ��ң�ر���ʱ��
            //     listAddNodeTail(dnp->bs_remote_ctrl_list, node);
            //     time_out = p_tele_check->on_time[0];
            // }
        }
        else
        {
            DNP_DEBUG("<< Send YT Operate >>");
            sendAnalogOrder(&comm2logic);
        }
        time_out = 30;
        ykyt_start_time = time(NULL);
        while(1)
        {
            if (error_flag)
            {
                add_cause = 255;
                break;
            }
            if(update_flag != rx_ptr->update_flag)
            {
                add_cause = rx_ptr->add_cause;
                break;
            }
            else if(time(NULL) - ykyt_start_time >= time_out)
            {
                DNP_DEBUG("Wait for operation return timeout!\n");
                break;
            }
            usleep(100000);
        }
        /* oper failed*/
        if(add_cause != 255)
        {
            DNP_DEBUG("Do Remote Ctrl Fail");
            p_tele_check->status = 4;
        }    
    }
    else if( (type==GRP_TYPE_ENABLE_VBI)            //��ѹ�塢��������ֵ
           ||(type==GRP_TYPE_PARAMETER)
           ||(type==GRP_TYPE_SETTING) )            
    {
        DNP_DEBUG("Setting vbi param");

        if(error_flag)
        {
            saveSettingValue(0);
            set_modified = 0;
        }
        else
        {
            DNP_DEBUG("set_write_num = %d", dnp->set_write_num);

            // OBJ_SG obj_section;
            // obj_section.info = *getSettingInfoByName("B01.MACRO_SECTION");
            // obj_section.val = *getDeviceSettingValue(obj_section.info.grp,obj_section.info.section,obj_section.info.inf);

            // int section = (int32)(obj_section.val.value.f_value);

            // DNP_DEBUG("section = %d", section);

            for(i=0;i<dnp->set_write_num;i++)
            {
                set_modified = 1;
                
                DNP_DEBUG("grp = %d  section = %d  index = %d val = %f", dnp->set_write_str[i].set_write_group,
                                                                         dnp->set_write_str[i].set_write_section,
                                                                         dnp->set_write_str[i].set_write_index,
                                                                         dnp->set_write_str[i].set_write_value.value.f_value);
                
                p_local_setting_value = setDeviceSettingValue(dnp->set_write_str[i].set_write_group,dnp->set_write_str[i].set_write_section
                                                              ,dnp->set_write_str[i].set_write_index,&(dnp->set_write_str[i].set_write_value));

                if(p_local_setting_value == NULL)
                {
                    DNP_DEBUG("write setting setDeviceSettingValue error\n");
                    p_tele_check->status = 12; // OUT_OF_RANGE
                    error_flag |= 0x01;
                }                
                else if(dnp->set_write_str[i].set_write_value.value.f_value != p_local_setting_value->value.f_value)
                {
                    DNP_DEBUG("write setting setDeviceSettingValue error\n");
                    p_tele_check->status = 12; // OUT_OF_RANGE
                    error_flag |= 0x02;
                }
            }            
        }
        
        if(set_modified)
        {
            if(error_flag)
            {
                saveSettingValue(0);
                DNP_DEBUG("Cancel saveSettingValue\n");
            }
            else
            {
                // ȷ������
                if(saveSettingValue(1)<0)
                {
                    p_tele_check->status = 4;
                    DNP_DEBUG("saveSettingValue error\n");
                }
                else
                {
                    DNP_DEBUG("saveSettingValue Success \n");
                }
            }
        }        
    }
    else if(type == GRP_TYPE_EXTEND)       
    {
        p_pos = strstr(p_item_info->sAddr,"extern_cmd");
        if (p_pos && (strlen(p_item_info->sAddr) > strlen("extern_cmd")))
        {
            extern_index = atoi(p_pos+strlen("extern_cmd"));
            if ((extern_index > 0) && (extern_index <= EXTERN_CMD_NUM))
            {
                p_tele_check->extern_index = extern_index-1;
                memcpy(&dnp->tele_check_bak, p_tele_check, sizeof(DNP_TELE_CHECK_STR));
                threadpool_add_job(pDnp30->p_thread_pool, externCmdCB, &dnp->tele_check_bak);
            }    
            else
            {
                p_tele_check->status = 4;
            }
        }
        else
        {
            p_tele_check->status = 4;
        }
    }
    else
    {
        DNP_DEBUG("Execute not accepted");
        p_tele_check->status = 3;
    }
    
    for (i = 0; i < obj_num - 1; i++)
    {
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len - 4 - 1 - i * p_tele_check->app_size] = 8; // ��д״̬��status
    }
    dnp->dnp_send_data.send_data.data_object[dnp->ap_len - 4 - 1 - (obj_num - 1) * p_tele_check->app_size] = p_tele_check->status; // ��д״̬��status

    dnp->set_write_num = 0;

    // //add node
    // DNP_DEBUG("ctrl_bs_mode = %d", pDnp30->ctrl_bs_mode);

    // if((pDnp30->ctrl_bs_mode >= 0) && (pDnp30->ctrl_bs_mode <= 2))
    // {
    //     DNP_TELE_CHECK_STR *node = (DNP_TELE_CHECK_STR *)calloc(1, sizeof(DNP_TELE_CHECK_STR));
    //     memcpy(node, p_tele_check, sizeof(DNP_TELE_CHECK_STR));
    //     //�趨ң�ر�����ʱʱ��
    //     // if(p_tele_check->off_time[0] <= p_tele_check->on_time[0])
    //     // {
    //     //     node->bs_overtime_cnt = pDnp30->ctrl_bs_timeout * 1000 / TIMER_MS;          //��ֵ��ʽ
    //     // }
    //     // else
    //     // {
    //     //     node->bs_overtime_cnt = (p_tele_check->off_time[0] - p_tele_check->on_time[0]) * 1000 / TIMER_MS;     //��ң�ر��Ļ�ʱ��
    //     // }
    //     DNP_DEBUG("On Timer = %d", p_tele_check->on_time[1]);
    //     node->bs_overtime_cnt = p_tele_check->on_time[1] / TIMER_MS + 1;
    //     node->remote_ctrl_index = p_tele_check->dnp_index[1];

    //     DNP_DEBUG("ctrl bs time cnt = %d", node->bs_overtime_cnt);
    //     pDnp30->to_dsp_bs_timeout = 0;
    //     pDnp30->to_dsp_bs_timeout = p_tele_check->on_time[1] & 0xffff;
    //     pDnp30->to_dsp_bs_timeout |= (p_tele_check->dnp_index[1] & 0xff) << 16;
    //     pDnp30->to_dsp_bs_timeout |= ((pDnp30->ctrl_bs_mode) & 0xff) << 24;

    //     DNP_DEBUG("to dsp bs timeout = %d  ctrl_index = %d  dev_mode = %d ", pDnp30->to_dsp_bs_timeout & 0xffff, 
    //                                                                         (pDnp30->to_dsp_bs_timeout >> 16) & 0xff,
    //                                                                         (pDnp30->to_dsp_bs_timeout >> 24) & 0xff);
    //     DNP_DEBUG("to_dsp_bs_timeout = %d", pDnp30->to_dsp_bs_timeout);
        
    //     writeOutVarVal((void *)&pDnp30->to_dsp_bs_timeout);
    //     listAddNodeTail(dnp->bs_remote_ctrl_list, node);
    // }
    
    memset(p_tele_check,0,sizeof(DNP_TELE_CHECK_STR));  //清空
    
    p_tele_check->ucHaveControl = 1;        /*获取控制权*/
    /*设置遥控控制权保活时间*/
    p_tele_check->usKeepAliveControl = 10000 / TIMER_MS;         /*遥控控制权固定保持3秒*/
    return NORMAL_SUCCESS;
}

/**
 * @brief   ȡ��ң��ѡ��
 * @param   DNPʵ��
*/
int cancelCurrentSelect(DNP *dnp, DNP_TELE_CHECK_STR *p_tele_check)
{
    COMM2LOGIC comm2logic;
    Uint8 local_cmd;
    ITEM_INFO *p_item_info;
    LOGIC2COMM *rx_ptr;        
    
    if(p_tele_check==&(dnp->telectrl_check))
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[p_tele_check->dnp_index[0]]);   
    else
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[p_tele_check->dnp_index[0]]);   
    
    // ���ң�ؿ��ػ���ң����׼���·���ң��ģ������
    if(  ((p_tele_check==&(dnp->telectrl_check))&&(p_item_info->type==GRP_TYPE_TELECTRL))
       ||((p_tele_check==&(dnp->teleregulate_check))&&(p_item_info->type==GRP_TYPE_TELEREGULATE)) )
    {
        if(p_tele_check==&(dnp->telectrl_check))
        {
            local_cmd = p_tele_check->recv_gid[0].c_value; // ˫����
        }
        else
        {
            local_cmd = 0x04;     // ����
        }
        rx_ptr = p_item_info->p_logic2comm;    
        comm2logic.link_addr = (Uint32)rx_ptr;
        comm2logic.console_id = p_tele_check->write_node[0];
        comm2logic.comm_id = DNP_COMM_ID;
        comm2logic.type = CANCEL;
        comm2logic.cmd = local_cmd;
        comm2logic.control_location = GWS_LOC;
        comm2logic.control_value = p_tele_check->recv_gid[0].f_value;
        if(p_tele_check==&(dnp->telectrl_check))
            sendDigitalOrder(&comm2logic);
        else
            sendAnalogOrder(&comm2logic);
    }
    return NORMAL_SUCCESS;
}


int processDnpDirectOperate(DNP *dnp)
{
    int  i,time_out;
    COMM2LOGIC comm2logic;
    Uint8 local_cmd;
    DNP_TELE_CHECK_STR *p_tele_check;
    ITEM_INFO *p_item_info;
    int add_cause = 0;
    time_t ykyt_start_time;
    LOGIC2COMM *rx_ptr;    
    char update_flag;
    int set_modified,error_flag;
    VALUE* p_local_setting_value;
    int extern_index;
    char *p_pos;
    Uint8 lv_status,obj_num=1;

    DNP_DEBUG("<< EXEC >>");
    
    
    dnp->ap_len = dnp->dnp_rcv_data.length - 4;
    dnp->saved_ap_len = dnp->ap_len;
    for(i=0;i<dnp->ap_len-4;i++)
    {
        dnp->dnp_send_data.send_data.data_object[i] = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[i];
    }
    
    if (dnpCtrlFormatCheck(dnp,0) == NORMAL_ERROR)
    {
        dnp->set_write_num = 0;

        if(dnp->telectrl_check.write_num[0])
        {
            lv_status = dnp->telectrl_check.status;
            memset(&(dnp->telectrl_check),0,sizeof(DNP_TELE_CHECK_STR));
        }
        else if(dnp->teleregulate_check.write_num[0])
        {
            lv_status = dnp->teleregulate_check.status;
            memset(&(dnp->teleregulate_check),0,sizeof(DNP_TELE_CHECK_STR));
        }       
        else       
        {
            lv_status = 0x04;
        }    
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = lv_status;
        return NORMAL_SUCCESS;
    }

    DNP_DEBUG("<< dnp->telectrl_check.write_num[0] = %d >>", dnp->telectrl_check.write_num[0]);

    // if(dnp->telectrl_check.write_num[0]&&(dnp->telectrl_check.in_progress==0))
    if(dnp->telectrl_check.write_num[0])
    {
        p_tele_check = &(dnp->telectrl_check);
    }
    else// if(dnp->teleregulate_check.write_num[0]&&(dnp->teleregulate_check.in_progress==0))
    {
        p_tele_check = &(dnp->teleregulate_check);
    }
    // if (p_tele_check->in_progress == 1)
    // {
        // DNP_DEBUG("in_progress==1, cancel current select\n");
        // cancelCurrentSelect(dnp, p_tele_check);        
    // }    
    
    DNP_DEBUG("<< p_tele_check->status = %d >>", p_tele_check->status);

    if (p_tele_check->status == 8)
    {
        obj_num = p_tele_check->write_num[0];
        p_tele_check->status = 0;
    }
    else if (p_tele_check->status)
    {
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = p_tele_check->status; // ��д״̬��status
        memset(p_tele_check,0,sizeof(DNP_TELE_CHECK_STR));
        return NORMAL_SUCCESS;
    }
    
    if(p_tele_check==&(dnp->telectrl_check))
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[p_tele_check->dnp_index[0]]);   
    else
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[p_tele_check->dnp_index[0]]);   
    
    
    if(  ((p_tele_check==&(dnp->telectrl_check))&&(p_item_info->type==GRP_TYPE_TELECTRL))
       ||((p_tele_check==&(dnp->teleregulate_check))&&(p_item_info->type==GRP_TYPE_TELEREGULATE)) )
    {
        DNP_DEBUG("<< Direct YK Operate Ready >>");

        if(p_tele_check==&(dnp->telectrl_check))
        {
            local_cmd = p_tele_check->recv_gid[0].c_value;
        }
        else
        {
            local_cmd = 0x04;     // ����
        }
        rx_ptr = p_item_info->p_logic2comm;    
        comm2logic.link_addr = (Uint32)rx_ptr;      
        comm2logic.console_id = p_tele_check->write_node[0];
        comm2logic.comm_id = DNP_COMM_ID;
        comm2logic.type = OPERATE;      //SELECT
        comm2logic.cmd = local_cmd;
        comm2logic.control_location = GWS_LOC;
        comm2logic.control_value = p_tele_check->recv_gid[0].f_value;
        update_flag = rx_ptr->update_flag; 
        if(p_tele_check==&(dnp->telectrl_check))
        {
            DNP_DEBUG("<< Send YK >>");
            sendDigitalOrder(&comm2logic);
        }
        else
        {
            DNP_DEBUG("<< Send YT >>");
            sendAnalogOrder(&comm2logic);
        }                
        /* check oper cause*/
        time_out = 30;
        ykyt_start_time = time(NULL);
        while(1)
        {
            if(update_flag != rx_ptr->update_flag)
            {
                add_cause = rx_ptr->add_cause;
                break;
            }
            else if(time(NULL) - ykyt_start_time >= time_out)
            {
                DNP_DEBUG("Wait for operation return timeout!\n");
                break;
            }
            usleep(100000);
        }

        /* oper failed*/
        if(add_cause != 255)
        {
            DNP_DEBUG("YK OR YT Failed");
            p_tele_check->status = 4;
        }       
        else
        {
            comm2logic.type = OPERATE;
            update_flag = rx_ptr->update_flag; 
            if(p_tele_check==&(dnp->telectrl_check))
                sendDigitalOrder(&comm2logic);
            else
                sendAnalogOrder(&comm2logic);

            ykyt_start_time = time(NULL);
            while(1)
            {
                if(update_flag != rx_ptr->update_flag)
                {
                    add_cause = rx_ptr->add_cause;
                    break;
                }
                else if(time(NULL) - ykyt_start_time >= time_out)
                {
                    DNP_DEBUG("Wait for operation return timeout!\n");
                    break;
                }
                usleep(100000);
            }

            /* oper failed*/
            if(add_cause != 255)
            {
                DNP_DEBUG("ң�ء�ң��ִ��ʧ��");
                // ����ң�ء�ң��ȡ������            
                comm2logic.type = CANCEL;
                if(p_tele_check==&(dnp->telectrl_check))
                    sendDigitalOrder(&comm2logic);
                else
                    sendAnalogOrder(&comm2logic);
                p_tele_check->status = 4;
            }             
        }        
    }
    else if( (p_item_info->type==GRP_TYPE_ENABLE_VBI)
           ||(p_item_info->type==GRP_TYPE_PARAMETER)
           ||(p_item_info->type==GRP_TYPE_SETTING) )            
    {
        set_modified = 0;
        error_flag = 0;
        // ʵ����dp->set_write_num=1
        for(i=0;i<dnp->set_write_num;i++)
        {
            set_modified = 1;
            p_local_setting_value = setDeviceSettingValue(dnp->set_write_str[i].set_write_group,dnp->set_write_str[i].set_write_section
                                                         ,dnp->set_write_str[i].set_write_index,&(dnp->set_write_str[i].set_write_value));
            
            if(p_local_setting_value == NULL)
            {
                DNP_DEBUG("write setting setDeviceSettingValue error\n");
                p_tele_check->status = 12; // OUT_OF_RANGE
                // dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1] = p_tele_check->status; // ��д״̬��status
                error_flag |= 0x04;
                // return NORMAL_SUCCESS;
            }            
            else if(dnp->set_write_str[i].set_write_value.value.f_value != p_local_setting_value->value.f_value)
            {
                DNP_DEBUG("return value not equal to write value\n");
                p_tele_check->status = 12; // OUT_OF_RANGE
                error_flag |= 0x01;
            }
        }
        
        if(set_modified)
        {
            if(error_flag)
            {
                // ȡ������,�����ж�saveSettingValue����ֵ
                saveSettingValue(0);
            }
            else
            {
                // ȷ������
                if(saveSettingValue(1)<0)
                {
                    p_tele_check->status = 12; // OUT_OF_RANGE
                    error_flag |= 0x02;
                    DNP_DEBUG("saveSettingValue error\n");
                }
            }
        }        
    }
    else if(p_item_info->type==GRP_TYPE_EXTEND)
    {
        p_pos = strstr(p_item_info->sAddr,"extern_cmd");
        if (p_pos && (strlen(p_item_info->sAddr)>strlen("B01.Dnp30.extern_cmd")))
        {
            extern_index = atoi(p_pos+strlen("extern_cmd"));
            if ((extern_index > 0) && (extern_index <= EXTERN_CMD_NUM))
            {
                p_tele_check->extern_index = extern_index-1;
                memcpy(&dnp->tele_check_bak, p_tele_check, sizeof(DNP_TELE_CHECK_STR));
                threadpool_add_job(pDnp30->p_thread_pool, externCmdCB, &dnp->tele_check_bak);
            }    
            else
            {
                p_tele_check->status = 4;
            }
        }
        else
        {
            p_tele_check->status = 4;
        }
    }
    else if(p_item_info->type == GRP_TYPE_FORWARD)   //命令转发
    {
        DNP_DEBUG("sAddr[%s]", p_item_info->sAddr);
        char msg_to_master[29];
        char ctrlName[20] = {0};
        int offset = 6;
        UINT8 bval = 0;

        if(p_tele_check==&(dnp->telectrl_check))  //遥控
        {
            //通过短地址获取控制出口名称
            // char *p = strstr(p_item_info->sAddr, "CTRL");
            char *p = strrchr(p_item_info->sAddr, '.'); //找到短地址最后一个点字符
            if(p != NULL)
            {
                memcpy(ctrlName, p+1, strlen(p+1));
                printf("ctrlName[%s] dstpid[%d]\n", ctrlName, p_item_info->dstpid);
                memset(msg_to_master, 0, sizeof(msg_to_master));
                msg_to_master[0] = YKYT_FORWARD_TYPE;//fifo,c 中需要的cmd_type
                msg_to_master[1] = self_pid;//src_pid
                msg_to_master[2] = 0;
                msg_to_master[3] = p_item_info->dstpid;
                msg_to_master[4] = YK_TYPE;//ykyt_type

                if((p_tele_check->control_code[0] == 0x03) || (p_tele_check->control_code[0] == 0x41))
                {
                    //合闸
                    bval = 1;
                }
                else if ((p_tele_check->control_code[0] == 0x04) || (p_tele_check->control_code[0] == 0x81))
                {
                    //跳闸
                    bval = 0;
                }
                putChar(msg_to_master, &offset, bval);
                putChar(msg_to_master, &offset, 0);
                putChar(msg_to_master, &offset, 0);
                putChar(msg_to_master, &offset, 0);
                memcpy(msg_to_master + 10, ctrlName, 20);
                sendYkMsgToMaster(msg_to_master, sizeof(msg_to_master), 0);
            }
        }
        else if(p_tele_check == &(dnp->teleregulate_check)) //遥调
        {
            //通过短地址获取遥调名称
            // char *p = strstr(p_item_info->sAddr, "YT");
            char *p = strrchr(p_item_info->sAddr, '.'); //找到短地址最后一个点字符
            if(p != NULL)
            {
                memcpy(ctrlName, p+1, strlen(p+1));
                printf("ctrlName[%s] dstpid[%d]\n", ctrlName, p_item_info->dstpid);
                memset(msg_to_master, 0, sizeof(msg_to_master));
                msg_to_master[0] = YKYT_FORWARD_TYPE;//fifo,c 中需要的cmd_type
                msg_to_master[1] = self_pid;//src_pid
                msg_to_master[2] = 0;
                msg_to_master[3] = p_item_info->dstpid;
                msg_to_master[4] = YT_TYPE;//ykyt_type
                msg_to_master[5] = 0;

                printf("ctrl f_val[%0.3f] \n", p_tele_check->recv_gid[0].f_value);
                uint8_t c_array[4] = {0};
                floatToBytes(p_tele_check->recv_gid[0].f_value, c_array);
                memcpy(msg_to_master+6, c_array, 4);
                memcpy(msg_to_master + 10, ctrlName, 20);
                sendYkMsgToMaster(msg_to_master, sizeof(msg_to_master), 0);
            }
        }
        else
        {
            perror("unknow type");
        }
    }
    else
    {
        DNP_DEBUG("Execute not accepted");
        p_tele_check->status = 3;
    }
    
    for (i=0; i<obj_num-1; i++)
    {
        dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1-i*p_tele_check->app_size] = 8; // ��д״̬��status
    }
    dnp->dnp_send_data.send_data.data_object[dnp->ap_len-4-1-(obj_num-1)*p_tele_check->app_size] = p_tele_check->status; // ��д״̬��status
    memset(p_tele_check,0,sizeof(DNP_TELE_CHECK_STR));
    return NORMAL_SUCCESS;
}

/**
 * @brief   ����ֱ����ȷ��
 * @param   DNPsʵ��
*/
int processDnpDirectOperateNoRe(DNP *dnp)
{
    processDnpDirectOperate(dnp);
    dnp->ap_len = 0;
    dnp->saved_ap_len = 0;
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processDnpColdRestart
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; -1:�����쳣
//Description: ����Ӧ�ò㹦���룺����������ʼ��DNP����
// ModifyTime: 
//--------------------------------------------------------------------
int processDnpColdRestart(DNP *dnp)
{
    Uint16 lv_time_delay_fine;
    
    if (0x08 == dnp->dnp_rcv_data.length)
    {
        lv_time_delay_fine = DNP_COLD_RESTART_TIME_DELAY;
        
        dnp->dnp_send_data.send_data.data_object[0] = 0x34;//Object
        dnp->dnp_send_data.send_data.data_object[1] = 0x02;//Variation
        dnp->dnp_send_data.send_data.data_object[2] = 0x07;//Qualifier
        dnp->dnp_send_data.send_data.data_object[3] = 0x01;//Range
        dnp->dnp_send_data.send_data.data_object[4] = lv_time_delay_fine&0xFF;
        dnp->dnp_send_data.send_data.data_object[5] = (lv_time_delay_fine>>8)&0xFF;
        dnp->ap_len = 10;
        dnp->saved_ap_len = dnp->ap_len;
        
        dnp->dnp_cold_restart_flag = 1; // ���յ���������־���ڶ�ʱ������������̻���
        // dnp->dnp_device_restart_flag = 0;
        dnp->dnp_request_timesyn_flag = 0;
        dnp->dnp_request_timesyn_cnt = 0;
    }
    else
    {
        DNP_DEBUG("Length of coldRestart fram = 0x%02X. It should be equal to 8", dnp->dnp_rcv_data.length);
        return -1;
	}
    
    return NORMAL_SUCCESS;
}





//--------------------------------------------------------------------
//   Function: processDnpStart
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; -1:�����쳣
//Description: ����Ӧ�ò㹦���룺����ָ��Ӧ�ó���
// ModifyTime: 
//--------------------------------------------------------------------
int processDnpStart(DNP *dnp)
{
    DNP_DEBUG("���ձ���Ӧ�ù�����FC = 0x%02X���ܴ���", dnp->dnp_rcv_data.rcv_data.struct_data.fc);
    dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processDnpStop
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; -1:�����쳣
//Description: ����Ӧ�ò㹦���룺ָֹͣ��Ӧ�ó���
// ModifyTime: 
//--------------------------------------------------------------------
int processDnpStop(DNP *dnp)
{
    DNP_DEBUG("���ձ���Ӧ�ù�����FC = 0x%02X���ܴ���", dnp->dnp_rcv_data.rcv_data.struct_data.fc);
    dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
    return NORMAL_SUCCESS;
}

/**
 * @brief   处理非请响应使能
 */
int processDnpUnsolicited(DNP *dnp)
{
    Uint8  lv_app_length, lv_app_count;
    Uint8  lv_request_qualifier;
    Uint16 lv_data_object;
    Uint8  lv_func;
    
    if (dnp->dnp_rcv_data.length < (Uint8)9)
    {
    	DNP_DEBUG("ʹ��ͻ������ʱ,���ݳ���0x%02XС��9", dnp->dnp_rcv_data.length); 
    	return -1;
    }

    //获取应用层功能码
    lv_func = dnp->dnp_rcv_data.rcv_data.struct_data.fc;
    if (dnp->unsol_en_old == 0) //检查会否支持非请响应报告
    {
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_OPFAIL;
        return NORMAL_SUCCESS;        
    }
    
    //获取应用层数据长度
    lv_app_length = dnp->dnp_rcv_data.length - 8;
    lv_app_count = 0;
    while (lv_app_count < lv_app_length)
    {
        //获取数据对象
        lv_data_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
    				 | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );

        lv_app_count+=2;
        //获取请求限定词
        lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];//qualifier
        //检查请求限定词是否为0x06
        if	(0x06 != lv_request_qualifier)		
        {
            DNP_DEBUG("Function20��21ֻ֧��qualifier:0x06,��֧��qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            break;
        }
        
        log_debug("lv_func[%d]  unsol_en_old[%d]  rec_init_null_uns_con[%d] lv_data_object[0x%x]", 
            lv_func, 
            dnp->unsol_en_old, 
            dnp->rec_init_null_uns_con,
            lv_data_object);

        switch(lv_data_object)
        {
            //class1
            case 0x3c02:
                if ((lv_func == 0x14) && (dnp->unsol_en_old))     //dnp->rec_init_null_uns_con == 1
                {
                    dnp->en_class1_unsol = 1;           //开启class1非请响应
                }
                else if (lv_func == 0x15)
                {
                    dnp->en_class1_unsol = 0;           //关闭class1非请响应
                }
                break;
            //class2
            case 0x3c03:
                if ((lv_func == 0x14) && (dnp->unsol_en_old))
                {
                    dnp->en_class2_unsol = 1;           //开启class2非请响应
                }
                else if (lv_func == 0x15)
                {
                    dnp->en_class2_unsol = 0;           //关闭class2非请响应
                }
                break;
            //class3
            case 0x3c04:
                if ((lv_func == 0x14) && (dnp->unsol_en_old))
                {
                    dnp->en_class3_unsol = 1;           //开启class3非请响应
                }
                else if (lv_func == 0x15)
                {
                    dnp->en_class3_unsol = 0;           //关闭class3非请响应
                }
                break;
            default:
                DNP_DEBUG("Unknown object:0x%x\n",lv_data_object);
                break;
        }
        log_trace("[%d %d %d] \n", dnp->en_class1_unsol, dnp->en_class2_unsol, dnp->en_class3_unsol);
    }
    
    if((dnp->en_class1_unsol==0)&&(dnp->en_class2_unsol==0)&&(dnp->has_deferred_req==0))
    {
        dnp->unsol_overtime_cnt = 0;
        dnp->has_deferred_req = 0;
    }
    return NORMAL_SUCCESS;
}


/**
 * @brief   �¼����ͷ���
 * @param   DNPʵ��
*/
int processDnpAssignClass(DNP *dnp)
{
    Uint8  lv_app_length, lv_app_count;
    Uint8  lv_request_qualifier;
    Uint16 lv_range_start, lv_range_stop;
    Uint16 lv_class_object,lv_data_object;
    Uint16 i=0;
    Uint8 local_class;

    //�жϽ������ݳ����Ƿ����
    if (dnp->dnp_rcv_data.length < (Uint8)9)
    {
    	DNP_DEBUG("�ٻ�����ʱ,���ݳ���0x%02XС��9", dnp->dnp_rcv_data.length); 
    	return -1;
    }
    
    
    lv_app_length = dnp->dnp_rcv_data.length - 8;//���ݶ��󳤶�


    lv_app_count = 0;
    while (lv_app_count < lv_app_length)
    {
        //ָ����class����
        lv_class_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
        					| (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );

        //�ж����ݶ����Ƿ�Ϊclass1��class2��class3�е�һ��
        if ((0x3c02 != lv_class_object)&&(0x3c03 != lv_class_object)&&(0x3c04 != lv_class_object))
        {
            DNP_DEBUG("Object��֧��: 0x%04X", lv_class_object);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            return -1;
        }                   
        lv_app_count+=2;

        //�����޶���
        lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];//qualifier
        
        if (0x06 != lv_request_qualifier)		
        {
            DNP_DEBUG("Function20��21ֻ֧��qualifier:0x06,��֧��qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            return -1;
        }
        
        // һ��class_object���ܶ�Ӧ�Ŷ��data_object
        while(1)
        {
            if(lv_app_count >= lv_app_length)
                break;
            if(dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]==0x3c)
                break;

            //��ȡ���ݶ���    
            lv_data_object = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count]<<8)
                                | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]) );
            lv_app_count+=2;
            //��ȡ�޶���
            lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];//qualifier
            
            //�����޶��ʻ�ȡ������Χ
            if (0x00 == lv_request_qualifier)
            {
                lv_range_start = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
                lv_range_stop = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
                lv_range_stop++;
            }
            else if (0x01 == lv_request_qualifier)
            {
                lv_range_start = ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
                                     | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
                lv_app_count+=2;
                lv_range_stop  =  ( (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
                                     | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
                lv_app_count+=2;
                lv_range_stop++;
            }
            else if (0x06 == lv_request_qualifier)
            {
                lv_range_start = 0;
                lv_range_stop  = 0xFFFF;		
            }
            else			
            {
                DNP_DEBUG("Function20��21֧�ֵ�qualifier����:0x00��0x01��0x06,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
                return -1;
            }
            local_class = (lv_class_object&0xff) - 1;       //1��2��3
            if (lv_data_object==0x100)              //class1ָ��Ϊ����������
            {
                for(i=lv_range_start;i<lv_range_stop;i++)
                {
                    if(i>=dnp_map[dnp->map_index].bi_item.num)
                        break;
                    dnp->p_bi_class[i] = local_class;
                }
            }
            else if (lv_data_object==0x1e00)      //class2ָ��Ϊģ��������
            {   
                for(i=lv_range_start;i<lv_range_stop;i++)
                {
                    if(i>=dnp_map[dnp->map_index].ai_item.num)
                        break;
                    dnp->p_ai_map_rel[i].class = local_class;
                }
            }
            // else if (lv_data_object==0x1400)
            // {
            // }
            else
            {
                DNP_DEBUG("��֧�ֵ�Object: 0x%04X", lv_data_object);
                return -1;
            }
        }
    }
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processAllObjects
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: �ҵ����ȼ������Ҫ���������ݣ�
//                 ���ô���������ֻ����ȷ�ϺͶ�������ʱ���ã�
//                 ����д�Ȳ�����ֱ�ӻظ���Ӧ���ģ������øú���
// ModifyTime: 
//--------------------------------------------------------------------
/**
 * @brief   ��������
*/
int processAllObjects(DNP *dnp)
{
    dnp->ap_len = 4;
    while ((dnp->ap_len < (DNP_APDU_LEN - MAX_DO_LEN))
    && (DNP_DO_NEED_PROCESS_FLAG == dnpCurrProcessDoOutStack(dnp)))
    {
		DNP_DEBUG("dnp->dnp_cur_process_do_index=%d",dnp->dnp_cur_process_do_index);
        if (NULL == dnp_support_do[dnp->dnp_cur_process_do_index].function)
        {
			// DNP_DEBUG("���ݶ���0x%04X�Ĵ�������Ϊ��", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
            dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].end_flag = 0;
            dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
        }
        else if (DNP_CURR_DO_PROCESS_FINISH == dnp_support_do[dnp->dnp_cur_process_do_index].function(dnp))
        {
			DNP_DEBUG("data_object [%u] ", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
            dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].end_flag = 0;
            dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
        }       
    }
    if (dnp->ap_len==4) dnp->ap_len = 0;
	return NORMAL_SUCCESS;
}

/**
 * @brief   
 * @param   
*/
int dnpGetFun(DNP *dnp)
{
	if (DNP_DO_NEED_PROCESS_FLAG == dnpCurrProcessDoOutStack(dnp))//����Ҫ�����Ķ���
	{
//		DNP_DEBUG("^^^^^^^^^^^dnp->dnp_cur_process_do_index=%d\n",dnp->dnp_cur_process_do_index);
		if (NULL == dnp_support_do[dnp->dnp_cur_process_do_index].function)
		{
//			DNP_DEBUG("���ݶ���0x%04X�Ĵ�������Ϊ��", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
			dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
			dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].end_flag = 0;
			dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
		}
		else if (DNP_CURR_DO_PROCESS_FINISH == dnp_support_do[dnp->dnp_cur_process_do_index].function(dnp))
		{
//			DNP_DEBUG("���ݶ���0x%04X�Ĵ����������", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
			dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
			dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].end_flag = 0;
			dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
		}
	}
	
	return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: dnpCurrProcessDoOutStack
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description:
//--------------------------------------------------------------------
int dnpCurrProcessDoOutStack(DNP *dnp)
{
    Uint16 lv_do_search_index;
    int8   lv_do_process_flag = DNP_NO_DO_NEED_PROCESS_FLAG;
    
    if (dnp->active==0) return lv_do_process_flag;
    
    for (lv_do_search_index = 0; lv_do_search_index < MAX_DNP_REQ_DO; lv_do_search_index++)    //遍历支持的处理函数
    {
        //判断请求执行栈请求标志是否需要处理
        if (DNP_DO_NEED_PROCESS_FLAG == dnp->dnp_req_do_stack[lv_do_search_index].request_flag)
        {
            //如果当前执行索引超出范围或者当前执行索引请求标志为不需要处理
            if ((dnp->dnp_cur_process_do_index >= MAX_DNP_REQ_DO)
                 || (DNP_NO_DO_NEED_PROCESS_FLAG == dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag) )
                  
            {
                dnp->dnp_cur_process_do_index = lv_do_search_index;
                lv_do_process_flag = DNP_DO_NEED_PROCESS_FLAG;
            }
            else
            {
                //当前执行索引和遍历索引优先级比较
                if (dnp->dnp_req_do_stack[lv_do_search_index].real_priority < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].real_priority)
                {
                    if (DNP_DO_NEED_PROCESS_FLAG == dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag)
                    {
                        dnp->dnp_cur_do_less_priority = dnp->dnp_cur_process_do_index;
                    }
                    dnp->dnp_cur_process_do_index = lv_do_search_index;
                    lv_do_process_flag = DNP_DO_NEED_PROCESS_FLAG;
                }
                else if (dnp->dnp_req_do_stack[lv_do_search_index].real_priority == dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].real_priority)
                {
                    lv_do_process_flag = DNP_DO_NEED_PROCESS_FLAG;
                }
            }
        }
    }

    if (DNP_NO_DO_NEED_PROCESS_FLAG == lv_do_process_flag)
    {
        dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
        dnp->dnp_cur_do_less_priority = DNP_NO_DO_NEED_PROCESS;
    }
    else if (dnp->dnp_cur_do_less_priority < MAX_DNP_REQ_DO)
    {
        if (DNP_DO_NEED_PROCESS_FLAG == dnp->dnp_req_do_stack[dnp->dnp_cur_do_less_priority].request_flag) 
        {
            if (dnp->dnp_req_do_stack[dnp->dnp_cur_do_less_priority].real_priority == dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].real_priority)
            {
                dnp->dnp_cur_process_do_index = dnp->dnp_cur_do_less_priority;
                dnp->dnp_cur_do_less_priority = DNP_NO_DO_NEED_PROCESS;
            }
        }
        else 
        {
            dnp->dnp_cur_do_less_priority = DNP_NO_DO_NEED_PROCESS;
        }
    }

    DNP_DEBUG("lv_do_process_flag = %d", lv_do_process_flag);

    return lv_do_process_flag;
}

/**
 * @brief   ��������0
 * 
*/
Uint8 handleVar0(DNP *dnp, Uint8 group)
{
    switch(group)
    {
        case 1:
            return Obj1DefVarTable[dnp->obj1_def_var];
            break;
        case 2:
            return Obj2DefVarTable[dnp->obj2_def_var];
            break;
        case 10:
            return Obj10DefVarTable[1];
            break;
        // case 10:
            // return Obj10DefVarTable[dnp->obj10_def_var];
            // break;
        case 20:
            return Obj20DefVarTable[dnp->obj20_def_var];
            break;
        case 22:
            return Obj22DefVarTable[dnp->obj22_def_var];
            break;
        case 30:
            return Obj30DefVarTable[dnp->obj30_def_var];
            break;
        case 32:
            return Obj32DefVarTable[dnp->obj32_def_var];
            break;
        case 34:
            return 2;
            break;
        case 40:
            return Obj40DefVarTable[dnp->obj40_def_var];
            break;
        default:
            // DNP_DEBUG("Unknow group:%d\n",group);
			return 0;
            break;
    }
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: dnpProcessDoObjHeader
//      Input: Uint16 fv_start_offset:
//             Uint16 fv_range_satart:
//             Uint16 fv_num_do:
//             DNP *dnp
//     Output: void
//     Return: int:
//Description: ����qualifierȷ���ظ����ݵķ�Χ
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int dnpProcessDoObjHeader(DNP *dnp, Uint16 fv_start_offset, Uint16 fv_range_start, Uint16 fv_do_num)
{
    Uint16  lv_do_range_stop;
    Uint16  lv_start_offset;
    
    lv_start_offset = fv_start_offset; 

    //填充对象组和变体



    dnp->dnp_send_data.send_data.data_object[lv_start_offset+0] = (dnp_support_do[dnp->dnp_cur_process_do_index].data_object>>8)&0xFF;
    dnp->dnp_send_data.send_data.data_object[lv_start_offset+1] = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
   
    //如果变体为0，调用相关处理器
    if(dnp->dnp_send_data.send_data.data_object[lv_start_offset+1]==0)
        dnp->dnp_send_data.send_data.data_object[lv_start_offset+1] = handleVar0(dnp, (dnp_support_do[dnp->dnp_cur_process_do_index].data_object>>8)&0xFF);
        // dnp->dnp_send_data.send_data.data_object[lv_start_offset+1] = dnp_support_do[dnp->dnp_cur_process_do_index+1].data_object&0xFF;
    //填充限定词
    dnp->dnp_send_data.send_data.data_object[lv_start_offset+2] = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_qualifier;

    // �������Ϊ0��˵��������Χ�������ʱstart range = stop range��Ҳ������NULL response
    if (fv_do_num == 0)
    {
        lv_do_range_stop = fv_range_start;
//        dnp->dnp_send_data.send_data.iin_h |= IIN_H_OVERFLOW;
        // DNP_DEBUG("there is not response data! start range = %d, data stop range = %d", fv_range_start,(fv_range_start-1));
    }
    else
    {
        lv_do_range_stop = fv_range_start + fv_do_num - 1;
    }

    //填充变程范围
    switch (dnp->dnp_send_data.send_data.data_object[lv_start_offset+2])
    {
        case 0x00:
        {
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+3] = fv_range_start&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+4] = lv_do_range_stop&0xFF;
            break;
        }
        case 0x01:
        {
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+3] = fv_range_start&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+4] = (fv_range_start>>8)&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+5] = lv_do_range_stop&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+6] = (lv_do_range_stop>>8)&0xFF;
            break;
        }
        case 0x07:
        case 0x17:
        case 0x27:
        {
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+3] = fv_do_num&0xFF;        
            break;
        }
        case 0x08:
        case 0x18:
        case 0x28:
        {
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+3] = fv_do_num&0xFF;
            dnp->dnp_send_data.send_data.data_object[lv_start_offset+4] = (fv_do_num>>8)&0xFF;
            break;
        }
        default:
        {
            DNP_DEBUG("response_qualifier 0x%02X unkown", dnp->dnp_send_data.send_data.data_object[lv_start_offset+2]);
            return -1;
        }
    }

    return NORMAL_SUCCESS;
}


//--------------------------------------------------------------------
//   Function: processDevAttrObject
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ��ȡװ�����ԣ�ObjectΪ0
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
// int processDevAttrObject(DNP *dnp)
// {
    // Uint16   lv_index;
    // Uint8   lv_pos=0;
    // Uint8   lv_bit_offset;
    // Uint16  lv_data_offset;
    // Uint16  lv_do_range_start;
    // Uint16  lv_do_num;

    // lv_data_offset = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    // lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;

    // dnp->ap_len = 4; // NULL response
    // lv_do_num = 0;
	
    // lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
    // if(lv_var<209)
    // {
        // DNP_DEBUG("Unknown var:%d of group 0",lv_var);
    // }    
    
    // while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    // {
        // lv_do_num = 0;
    // }

    // if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)//�������
    // {
        // return DNP_CURR_DO_PROCESS_FINISH;
    // }
    // else
    // {
        // return DNP_CURR_DO_PROCESSING;
    // }
// }

//--------------------------------------------------------------------
//   Function: processBinWithStatus
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ����ȫң�Ż��߶���Χң�ű��ģ���������Ԫ�������롢�Լ�
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
/**
 * ����ȫң�Ż��߶���Χң�ű��ģ���������Ԫ�������롢�Լ�
 * @brief   �����������������
 * @param   DNPʵ��
*/
int processBinInObject(DNP *dnp)
{
    Uint16   lv_index;
    Uint8   lv_pos=0;
    Uint8   lv_bit_offset;
    Uint16  lv_data_offset = dnp->ap_len - 4;
    Uint16  new_objhdr_offset;
    Uint16  lv_do_range_start;
    Uint16  lv_do_num;

    SIGNAL_VALUE *p_signal_value;
    IN_VALUE *p_in_value;
    Uint8 lv_var;
    
    new_objhdr_offset = lv_data_offset;
    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index + dnp->di_start_seq;  //+1000

    lv_do_num = 0;

    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop > dnp_map[dnp->map_index].bi_item.num)
    {
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop = dnp_map[dnp->map_index].bi_item.num;
    }
    
    lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
    if(lv_var==0)
        lv_var = Obj1DefVarTable[dnp->obj1_def_var];
	
    while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        lv_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
        lv_pos = 0;
        if(dnp_map[dnp->map_index].bi_item.item[lv_index].valid)
        {            

            if((p_signal_value = dnp_map[dnp->map_index].bi_item.item[lv_index].p_signal_value))
            {
                if((p_in_value = getInVarVal(p_signal_value)))
                {
                    lv_pos = (p_in_value->c_value&0x01);
                    // DNP_DEBUG("lv_pos = %d  c_value = %d \n", lv_pos, p_in_value->c_value);
                }
                else
                {
                    dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
                    DNP_DEBUG("Dnp binchg value %d is NULL", lv_index);                    
                }
            }
        }
        if (0x01 == lv_var)    
        {
            lv_bit_offset = lv_do_num & 0x7;
            if (0 == lv_bit_offset)
            {
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0;
            }
            dnp->dnp_send_data.send_data.data_object[lv_data_offset - 1] |= (lv_pos << lv_bit_offset);      
        }
        else if (0x02 == lv_var)    
        {
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (lv_pos << 7);          
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            DNP_DEBUG("��֧�ֵ����ݶ���0x%04X", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            return DNP_CURR_DO_PROCESS_FINISH;
        }
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index++;
        lv_do_num++;
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)
        {
            break;
        }
    }
    
    if (lv_do_num == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4;   //应用层负载数据长度
    }
    dnp->saved_ap_len = dnp->ap_len;
    
    //填充对象+限定词+变程
    if (0 != dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_num))       
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    else
    {
        return DNP_CURR_DO_PROCESSING;
    }
}

/**
 * ��վ��ȡ�豸����ѹ��״̬
 * ��ȡBinary Output Status��������ѹ�塢(ң�أ��ݲ�֧��)  
 * @brief   �������������
*/
int processBinOutObject(DNP *dnp)
{
    int16   lv_index;
    Uint8   lv_pos;
    Uint16  lv_data_offset = dnp->ap_len - 4;
    Uint16  new_objhdr_offset;
    Uint16  lv_do_range_start;
    Uint16  lv_do_num;
    int32   lv_analog=0;
    ITEM_INFO *p_item_info;
    SETTING *p_setting;
    VALUE *value_ptr;
    double local_double_value;
    Uint8 lv_var;

    new_objhdr_offset = lv_data_offset;     //�����ͻ�����ƫ�Ƶ�����ͷ�ֽ�λ��
    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;

    lv_do_num = 0;

    DNP_DEBUG("Exec >> ");
    
    //ȫrange_stop=0xFFFF
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop > dnp_map[dnp->map_index].bo_item.num)
    {
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop = dnp_map[dnp->map_index].bo_item.num;
    }
	
    while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        lv_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
        p_item_info = &(dnp_map[dnp->map_index].bo_item.item[lv_index]);
        
        lv_pos = 0;
        if((dnp_map[dnp->map_index].bi_item.item[lv_index].valid)
        && (p_item_info->type==GRP_TYPE_ENABLE_VBI))
        {        
            p_setting = &(p_item_info->setting_info);
            value_ptr = getDeviceSettingValue(p_setting->grp,1,p_setting->inf);     //��ȡ��ѹ�嶨ֵ��ֵ
            if(value_ptr==NULL)
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
                DNP_DEBUG("value_ptr is NULL\n");
                return DNP_CURR_DO_PROCESS_FINISH;
            }    
            local_double_value = value_ptr->value.f_value;
            lv_analog = rint(local_double_value); // ��������
            lv_pos = (lv_analog&0x01);
            
            // Զ��Ͷ�����ź����Ӳ�������Ϊ0ʱ��Local��־
            if (pDnp30->p_remote_control_input != (Uint8 *)null_value)
            {
                getInVarVal((void *)pDnp30->p_remote_control_input);        //��ֹң��
                if (*pDnp30->p_remote_control_input == 0)
                {
                    dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;   //����豸Ϊ����λ��
                }
            }
            // Զ���޸���ѹ��û��Ͷ��
            if (pDnp30->remote_control_vlink == 0)
            {
                dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;
            }
        }

        lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
        if((lv_var==0)|| (0x02 == lv_var))
        {
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (lv_pos << 7);  //����״̬
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            DNP_DEBUG("��֧�ֵ����ݶ���0x%04X", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            return DNP_CURR_DO_PROCESS_FINISH;
        }
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index++;
        lv_do_num++;
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)//����������ݳ���2048
        {
            break;
        }
    }
    
    if (lv_do_num == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4; // 4��ʾac��fc��iin_l��iin_h
    }
    dnp->saved_ap_len = dnp->ap_len;
    
    if (0 != dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_num))
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)//�������
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    else
    {
        return DNP_CURR_DO_PROCESSING;
    }
}

//--------------------------------------------------------------------
//   Function: processDnpAnaRpt
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ����ģ�������ģ�����ң���ģ����;
//             ���pDnp30->setting_read_formatΪ1���򻹰�����ֵ
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processAnaInObject(DNP *dnp)
{
    int16   lv_index=0;
    int     lv_analog_int=0;
    float   lv_analog=0.0;
    Uint16  lv_data_offset = dnp->ap_len - 4;
    Uint16  new_objhdr_offset;
    Uint16  lv_do_range_start;
    Uint16  lv_do_num;
    Uint8 lv_var,is_unsigned;
    int ret,lv_factor;
    Uint32 const *lv_p_data;
    ITEM_INFO *p_item_info;


    //DNP_DEBUG("Exce >>");

    new_objhdr_offset = lv_data_offset;    

    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index + dnp->ai_start_seq;       //+1000是规定起始索偏移量

    lv_do_num = 0;    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop > dnp_map[dnp->map_index].ai_item.num)
    {
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop = dnp_map[dnp->map_index].ai_item.num;
    }
	
    while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        lv_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;

        // DNP_DEBUG("dnp->map_index = %d", dnp->map_index);

        p_item_info = &(dnp_map[dnp->map_index].ai_item.item[lv_index]);    
        lv_factor = p_item_info->factor; 

        // DNP_DEBUG("valid = %d  factor = %d class = %d sAddr = %s ", p_item_info->valid,
        //                                                             p_item_info->factor,
        //                                                             p_item_info->class,
        //                                                             p_item_info->sAddr);

        ret = getAiAoValue(dnp, p_item_info, &lv_analog); 
        if(ret==NORMAL_ERROR)
        {
            lv_analog = dnp->p_ai_map_rel[lv_index].old_value;
            //DNP_DEBUG("get AI data error,index:%d",lv_index);
        }
        else
        {   
            dnp->p_ai_map_rel[lv_index].old_value = lv_analog;
        }

        is_unsigned = judgeDescSign(p_item_info->p_signal_desc); 
        //DNP_DEBUG("F: %s L: %d lv_analog = %f lv_factor[%u] is_unsigned[%u]\n",__FILE__, __LINE__, lv_analog, lv_factor, is_unsigned);

        lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;

        if(lv_var==0)
            lv_var = Obj30DefVarTable[dnp->obj30_def_var];

        uint8_t sampChannleType = 0;

        if ((0x01 == lv_var) || 
           (0x03 == lv_var))
        {
            // 32-bit with flag 32-bit with flag           
            if (0x01 == lv_var)
            {
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;  
            }        
            if(p_item_info->type != GRP_TYPE_FORWARD)
            {
                lv_analog_int = map_double_to_int16(lv_analog, sampChannleType);     //线性映射
                if(abs(lv_analog_int - p_item_info->lv_analog_int_last) >= pDnp30->analogChgThreshold)       //检查阈值
                {
                    p_item_info->lv_analog_int_last =  lv_analog_int;
                    //printf("The analog quantity exceeds the threshold.");
                }
                else
                {
                    lv_analog_int = p_item_info->lv_analog_int_last;
                }
            }    
            else
            {
                if(is_unsigned)
                    lv_analog_int = (Uint32)rint(lv_analog*lv_factor);
                else
                    lv_analog_int = (int32)rint(lv_analog*lv_factor);
                
            }
            // DNP_DEBUG("lv_analog_int[%d]", lv_analog_int); 
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(lv_analog_int);
        }
        else if (    (0x02 == lv_var)
                  || (0x04 == lv_var))
        {
            // 16-bit with flag 16-bit without flag
            if (0x02 == lv_var)
            {
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01; 
            }
            // SETTING *setInfo = getSettingInfoByName("B05.RT5164_SAMP.CH01_SAMP_TYPE");
            // if (setInfo)
            // {
            //     VALUE *setVal = getDeviceSettingValue(setInfo->grp, setInfo->section, setInfo->inf);
            //     sampChannleType = (uint8_t)setVal->value.f_value;
            // }
            if(p_item_info->type != GRP_TYPE_FORWARD)
            {
                lv_analog_int = map_double_to_int16(lv_analog, sampChannleType);     //线性映射
                if(abs(lv_analog_int - p_item_info->lv_analog_int_last) >= pDnp30->analogChgThreshold)       //检查阈值
                {
                    p_item_info->lv_analog_int_last =  lv_analog_int;
                }
                else
                {
                    lv_analog_int = p_item_info->lv_analog_int_last;
                }
                
                if (lv_analog_int < -32768)
                {
                    if (0x02 == lv_var)
                        dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;
                    lv_analog_int = -32768;
                }
                else if (lv_analog_int > 32767)
                {
                    if (0x02 == lv_var)
                        dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;
                    lv_analog_int = 32767;
                }
            }
            else
            {
                if(is_unsigned)
                    lv_analog_int = (Uint32)rint(lv_analog*lv_factor);
                else
                    lv_analog_int = (int32)rint(lv_analog*lv_factor);
            }
            // DNP_DEBUG("lv_analog_int[%d]", lv_analog_int); 
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
        }
        else if ( 0x05 == lv_var)  
        { 
            // Single-prec flt-pt with flag
            VAL_4B val;
            val.f = lv_analog;
            // lv_p_data = (Uint32 const *)(&lv_analog);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(val.ui);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(val.ui);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(val.ui);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(val.ui);
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            DNP_DEBUG("%04X", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            return DNP_CURR_DO_PROCESS_FINISH;
        }

        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index++;
        lv_do_num++;
		
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)
        {
            break;
        }
    }
    
    if (lv_do_num == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4; // 4��ʾac��fc��iin_l��iin_h
    }
    dnp->saved_ap_len = dnp->ap_len;

    if (0 != dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_num)) 
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)//�������
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    else
    {
        return DNP_CURR_DO_PROCESSING;
    }
}


//--------------------------------------------------------------------
//   Function: processAnaDeadbandObject
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ����ģ����������������
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processAnaDeadbandObject(DNP *dnp)
{
    int16   lv_index=0;
    int32   lv_analog_int=0;
    float   lv_analog=0.0;
    Uint16  lv_data_offset = dnp->ap_len - 4;
    Uint16  new_objhdr_offset;
    Uint16  lv_do_range_start;
    Uint16  lv_do_num;
    Uint8 lv_var;
    Uint32 const *lv_p_data;

    DNP_DEBUG("Exce >>");

    new_objhdr_offset = lv_data_offset;
    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;

    lv_do_num = 0;    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop > dnp_map[dnp->map_index].ai_item.num)
    {
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop = dnp_map[dnp->map_index].ai_item.num;
    }
	
    while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        lv_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
        lv_analog = dnp->p_ai_map_rel[lv_index].deadband;
        lv_analog_int = (int32)rint(lv_analog);

        lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
        if(lv_var==0)
            lv_var = handleVar0(dnp, 34);
            
        if (0x01 == lv_var)
        {// 16-bit
            if (lv_analog_int < -32768)
            {
                lv_analog_int = -32768;//��Сֵ
            }
            else if (lv_analog_int > 32767)
            {
                lv_analog_int = 32767;//���ֵ
            }
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
        }
        else if (0x02 == lv_var)
        {// 32-bit         
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(lv_analog_int);
        }
        else if (0x03== lv_var)
        { // Single-prec flt-pt with flag
            lv_p_data = (Uint32 const *)(&lv_analog);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(*lv_p_data);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(*lv_p_data);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(*lv_p_data);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(*lv_p_data);
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
            DNP_DEBUG("��֧�ֵ����ݶ���0x%04X", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            return DNP_CURR_DO_PROCESS_FINISH;
        }

        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index++;
        lv_do_num++;
		
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)//����������ݳ���2048
        {
            break;
        }
    }
    
    if (lv_do_num == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4; // 4��ʾac��fc��iin_l��iin_h
    }
    dnp->saved_ap_len = dnp->ap_len;
    
    if (0 != dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_num))
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)//�������
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    else
    {
        return DNP_CURR_DO_PROCESSING;
    }
}

//--------------------------------------------------------------------
//   Function: processWriteDeadband
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: дģ��������
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processWriteDeadband(DNP *dnp)
{   
    Uint8  lv_app_count;
    Uint8  lv_request_qualifier;
    Uint16 lv_range_start, lv_range_stop, lv_var_num, lv_index;
    Uint16 lv_data_object;
    Uint16 i=0,j;
    Uint8 lv_var, *p_obj;
    UNION_4BYTE_VALUE union_4byte_value;

    if (dnp->dnp_rcv_data.length < (Uint8)9)
    {
        DNP_DEBUG("�ٻ�����ʱ,���ݳ���0x%02XС��9", dnp->dnp_rcv_data.length); 
        return -1;
    }
            
    p_obj = dnp->dnp_rcv_data.rcv_data.struct_data.data_object;
    lv_app_count = 0;
    lv_data_object = ( (p_obj[lv_app_count]<<8)
                     | (p_obj[lv_app_count+1]) );
    
    if ((lv_data_object&0xff)==0)
    {
       lv_var = handleVar0(dnp, 34);
    }
    else
    {
        lv_var = lv_data_object&0xff;
    }
    
    lv_app_count+=2;
    lv_request_qualifier = p_obj[lv_app_count++];//qualifier

    switch (lv_request_qualifier)
    {
    case 0x00:
    case 0x01:
        if(lv_request_qualifier == 0x00)
        {
            lv_range_start = p_obj[lv_app_count];
            lv_range_stop = p_obj[lv_app_count];
        }
        else
        {        
            lv_range_start = ( (p_obj[lv_app_count])
                             | (p_obj[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_range_stop  =  ( (p_obj[lv_app_count])
                              | (p_obj[lv_app_count+1]<<8) );
        }
        lv_app_count+=2;
        for(i=lv_range_start;i<lv_range_stop;i++)
        {
            if(i>=dnp_map[dnp->map_index].ai_item.num)
                break;
            if (lv_var == 0x01)
            {
                dnp->p_ai_map_rel[i].deadband =  ( (p_obj[lv_app_count]) | (p_obj[lv_app_count+1]<<8) );
                lv_app_count+=2;
            }
            else if (lv_var == 0x02)
            {
                dnp->p_ai_map_rel[i].deadband =  ( (p_obj[lv_app_count]) | (p_obj[lv_app_count+1]<<8) 
                                                                      |(p_obj[lv_app_count+2]<<16)          
                                                                      | p_obj[lv_app_count+3]<<24);
                lv_app_count+=4;
            }
            else
            {
                union_4byte_value.i = 0;
                for(j=0;j<4;j++)
                    union_4byte_value.i |= (p_obj[lv_app_count+j]<<(j*8));
                dnp->p_ai_map_rel[i].deadband = union_4byte_value.f;
                lv_app_count+=4;
            }
        }
        break;
    case 0x17:
    case 0x28:
        if(lv_request_qualifier == 0x17)
        {
            lv_var_num = p_obj[lv_app_count++];
        }
        else
        {        
            lv_var_num = ( (p_obj[lv_app_count])
                         | (p_obj[lv_app_count+1]<<8) );
            lv_app_count+=2;
        }
        for(i=0; i<lv_var_num; i++)
        {
                
            if(lv_request_qualifier == 0x17)
            {
                lv_index = p_obj[lv_app_count++];
            }
            else
            {        
                lv_index = ( (p_obj[lv_app_count])
                           | (p_obj[lv_app_count+1]<<8) );
                lv_app_count+=2;
            }
            if(lv_index>=dnp_map[dnp->map_index].ai_item.num)
                break;
            if (lv_var == 0x01)
            {
                dnp->p_ai_map_rel[lv_index].deadband =  ( (p_obj[lv_app_count]) | (p_obj[lv_app_count+1]<<8) );
                lv_app_count+=2;
            }
            else if (lv_var == 0x02)
            {
                dnp->p_ai_map_rel[lv_index].deadband =  ( (p_obj[lv_app_count]) | (p_obj[lv_app_count+1]<<8) 
                    |(p_obj[lv_app_count+2]<<16)          
                    | p_obj[lv_app_count+3]<<24);
                lv_app_count+=4;
            }
            else
            {
                union_4byte_value.i = 0;
                for(j=0;j<4;j++)
                    union_4byte_value.i |= (p_obj[lv_app_count+j]<<(j*8));
                dnp->p_ai_map_rel[lv_index].deadband = union_4byte_value.f;
                lv_app_count+=4;
            }
        }
        break;
    default:
        DNP_DEBUG("Object 32��֧��qualifier: 0x%02X", lv_request_qualifier);
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        return NORMAL_ERROR;
    }    

    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processAnaChgObject
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ����ģ�������ģ������仯ң��
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processAnaChgObject(DNP *dnp)
{
    // Uint16  lv_data_offset;
    Uint8   lv_request_qualifier;
    int   lv_process_flag=DNP_CURR_DO_PROCESS_FINISH;

    DNP_DEBUG("Exce >>");
    
    if(dnp->active==0) return DNP_CURR_DO_PROCESS_FINISH;
    
    //�����޶���
    lv_request_qualifier = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_qualifier;
    if ((lv_request_qualifier == 0x06) || (lv_request_qualifier == 0x07) ||(lv_request_qualifier == 0x08))
    {
        // lv_data_offset = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    }
    else
    {
        DNP_DEBUG("Analog Input Change֧�ֵ�qualifier����:0x06��0x07��0x08,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    // dnp->ap_len += 4;
    if(dnp->ai_chg_num)
    {
        if (genrtClassRptFromList(dnp, 0, UNS_AI_TYPE) != DNP_SOE_CURR_FINISH)
        {
            lv_process_flag = DNP_CURR_DO_PROCESSING;
        }
        else
        {
            lv_process_flag = DNP_CURR_DO_PROCESS_FINISH;
        }
        dnp->dnp_request_apconfirm_flag = 1;
    }
    return lv_process_flag;
}

//--------------------------------------------------------------------
//   Function: processAnaOutObject
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ����ģ����������ģ���ֵ���š�(ң�����ݲ�֧��)����ֵ��pDnp30->setting_read_formatΪ0ʱ������ֵ��
//             ��ֵ���š�ң����������
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processAnaOutObject(DNP *dnp)
{
    int16   lv_index=0;
    float   lv_analog;
    int32   lv_analog_int;
    DESCRIPTION *p_signal_desc=NULL;
    Uint16  lv_data_offset = dnp->ap_len - 4;
    Uint16  new_objhdr_offset;
    Uint16  lv_do_range_start;
    Uint16  lv_do_num;
    ITEM_INFO *p_item_info;
    Uint8 lv_var;  
    Uint32 const *lv_p_data;   
    int ret, lv_factor,is_unsigned;

    DNP_DEBUG("Exce >>");

    new_objhdr_offset = lv_data_offset;
    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;

    lv_do_num = 0;
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop >= dnp_map[dnp->map_index].ao_item.num)
    {
        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop = dnp_map[dnp->map_index].ao_item.num;
    }
	
    while (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index < dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)
    {
        lv_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
        p_item_info = &(dnp_map[dnp->map_index].ao_item.item[lv_index]);
        p_signal_desc = p_item_info->p_signal_desc;
        lv_factor = p_item_info->factor;
        ret = getAiAoValue(dnp, p_item_info, &lv_analog);
        if(ret==NORMAL_ERROR)
        {
            lv_analog_int = 0;
            DNP_DEBUG("get AO data error,index:%d",lv_index);
        }      
        else
        {
            is_unsigned = judgeDescSign(p_signal_desc);
            if(is_unsigned)
                lv_analog_int = (Uint32)rint(lv_analog*lv_factor);
            else
                lv_analog_int = (int32)rint(lv_analog*lv_factor);
        }

        lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xFF;
        if(lv_var==0)
            lv_var = Obj40DefVarTable[dnp->obj40_def_var];
        
        DNP_DEBUG("lv_var = %d", lv_var);
        if (0x01 == lv_var)
        {
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01; 
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(lv_analog_int);
        }
        else if (0x02 == lv_var)
        {
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;             
            if ( (p_signal_desc != NULL) && (p_signal_desc->type != STRING_TYPE))
            {
                if (lv_analog_int < -32768)
                {
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;//��ʶλ������ޱ�ʶ��ᱻ����
                    lv_analog_int = -32768;//��Сֵ
                }
                else if (lv_analog_int > 32767)
                {
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;//��ʶλ������ޱ�ʶ��ᱻ����
                    lv_analog_int = 32767;//���ֵ
                }
            }
            
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
        }
        else if (0x03 == lv_var)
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
            DNP_DEBUG("unsuppot object 0x%04X", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
            return DNP_CURR_DO_PROCESS_FINISH;
        }

        dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index++;
        lv_do_num++;
		
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)//����������ݳ���2048
        {
            break;
        }
    }
    
    if (lv_do_num == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4; // 4��ʾac��fc��iin_l��iin_h
    }
    dnp->saved_ap_len = dnp->ap_len;
    
    if (0 != dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_num))
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    
    if (dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index >= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop)//�������
    {
        return DNP_CURR_DO_PROCESS_FINISH;
    }
    else
    {
        return DNP_CURR_DO_PROCESSING;
    }
}

//--------------------------------------------------------------------
//   Function: processBinChgObject
//      Input: DNP *dnp:
//     Output: void
//     Return: int:
//Description: ������λ����
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processBinChgObject(DNP *dnp)
{
    // Uint16 lv_do_num;
    Uint8  lv_request_qualifier, lv_var;
    int   lv_process_flag=DNP_CURR_DO_PROCESS_FINISH;
    
    // dnp->ap_len = 4;    
    if(dnp->active==0) return DNP_CURR_DO_PROCESS_FINISH;
    
    lv_request_qualifier = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_qualifier;
    if ((lv_request_qualifier == 0x06) || (lv_request_qualifier == 0x07) ||(lv_request_qualifier == 0x08))
    {
        // lv_do_num = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop;
    }
    else
    {
        DNP_DEBUG("Binary Input Change֧�ֵ�qualifier����:0x06��0x07��0x08,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        return DNP_CURR_DO_PROCESS_FINISH;
    }      

    lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xff;
    if(lv_var == 0x03)
    {
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
        return DNP_CURR_DO_PROCESS_FINISH;
    }

    if(dnp->bi_chg_num)
    {
        // if (genrtDnpBinChgRpt(dnp) != DNP_SOE_CURR_FINISH)
        if (genrtClassRptFromList(dnp, 0, UNS_SOE_TYPE) != DNP_SOE_CURR_FINISH)
        {
            lv_process_flag = DNP_CURR_DO_PROCESSING;
        }
        else
        {        
            lv_process_flag = DNP_CURR_DO_PROCESS_FINISH;           
        }
        dnp->dnp_request_apconfirm_flag = 1;
    }
    
    return lv_process_flag;
}

//--------------------------------------------------------------------
//   Function: processTimeObject
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: ��װ�õ�ʱ��
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processTimeObject(DNP *dnp)
{
    DNP_TIME lv_dnp_time_ms;
	struct timeval sys_timeval;
    Uint16  lv_data_offset = dnp->ap_len - 4;

    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x32;//Object
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;//Variation
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x07;//Qualifier
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;//Range

    //�˴�û�п��ǹ�����ʱ	
    //sys_timeval.tv_sec = systime.second;
    //sys_timeval.tv_usec = systime.usecond;
    gettimeofday(&sys_timeval,NULL);
    lv_dnp_time_ms = dnpTimevalToMsTimeCal(sys_timeval);
	
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[0];
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[1];
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[2];
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[3];
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[4];
    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_dnp_time_ms.ms[5];
    dnp->ap_len = lv_data_offset;
    dnp->saved_ap_len = dnp->ap_len;

    return DNP_CURR_DO_PROCESS_FINISH;
    
}

//--------------------------------------------------------------------
//   Function: processClassOne
//      Input: DNP *dnp
//      Input: Uint8 class
//     Output: void
//     Return: int:
//Description:
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassData(DNP *dnp, Uint8 class)
{
    int lv_process_flag = DNP_CURR_DO_PROCESS_FINISH;
    Uint8 lv_request_qualifier;
    // dnp->ap_len = 4;    
    if(dnp->active==0) return DNP_CURR_DO_PROCESS_FINISH;
    
    lv_request_qualifier = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_qualifier;

    //检查请求限定词是否合法
    if ((lv_request_qualifier != 0x06) && (lv_request_qualifier != 0x07) &&(lv_request_qualifier != 0x08))
    {
        DNP_DEBUG("Use illegal request qualifiers: 0x%02X", lv_request_qualifier);
        dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        return DNP_CURR_DO_PROCESS_FINISH;
    }      

    if(dnp->event_list_buf->buf_num)
    {
        if (genrtClassRptFromList(dnp, class, UNS_NULL_TYPE) != DNP_SOE_CURR_FINISH)
        {
            lv_process_flag = DNP_CURR_DO_PROCESSING;
        }
        else
        {
            lv_process_flag = DNP_CURR_DO_PROCESS_FINISH;
        }
		if (class == 0xff)
		{
			int i=0;
			for (i=0;i<3;i++)
			{
				if (dnp->class_in_buf[i] > 0)
				{
					dnp->dnp_request_apconfirm_flag = 1;
					break;
				}
			}
		}
		else
		{
			if (dnp->class_in_buf[class-1] > 0)
				dnp->dnp_request_apconfirm_flag = 1;
		}
    }
    // else
    // {
        // lv_process_flag = DNP_CURR_DO_PROCESS_FINISH;
        // dnp->dnp_request_apconfirm_flag = 1;
    // }
    
    // DNP_DEBUG("request_flag:%d,lv_process_flag:%d\n",dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag,lv_process_flag);
    return lv_process_flag;
}

//--------------------------------------------------------------------
//   Function: processClassOne
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: װ��һ�����ݴ���
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassOne(DNP *dnp)
{
    // printf(" processClassOne \n");
    return processClassData(dnp, 1);
}

//--------------------------------------------------------------------
//   Function: processClassTwo
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: װ�ö������ݴ���
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassTwo(DNP *dnp)
{
    // printf(" processClassTwo \n");
    return processClassData(dnp, 2);
}

//--------------------------------------------------------------------
//   Function: processClassThree
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: װ���������ݴ���
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassThree(DNP *dnp)
{
    // printf(" processClassThree \n");
    return processClassData(dnp, 3);
}

//--------------------------------------------------------------------
//   Function: processClassEvent
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: װ������event���ݴ���
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassEvent(DNP *dnp)
{
    // printf(" processClassEvent \n");
    return processClassData(dnp, 0xff);
}

//--------------------------------------------------------------------
//   Function: processClassZero
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: װ��0�����ݴ���
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processClassZero(DNP *dnp)
{
    Uint8  lv_class_one_search_index;
    Uint8  lv_obj_search_index;
    int first_index = -1;
    Uint16 lv_cur_process_do_index_temp = dnp->dnp_cur_process_do_index;
    
    // log_trace("dnp->obj1_def_var = %ld  dnp->obj30_def_var = %ld dnp->obj40_def_var = %ld", 
    //     dnp->obj1_def_var,
    //     dnp->obj30_def_var,
    //     dnp->obj40_def_var
    //     );
    
    //开关量
    dnp_class_zero_element[0] = (0x01<<8) + Obj1DefVarTable[dnp->obj1_def_var];         
    // dnp_class_zero_element[1] = (0x0a<<8) + Obj10DefVarTable[dnp->obj10_def_var];     
    //模拟量
    dnp_class_zero_element[2] = (0x1e<<8) + Obj30DefVarTable[dnp->obj30_def_var];       
    // dnp_class_zero_element[3] = (0x28<<8) + Obj40DefVarTable[dnp->obj40_def_var];       

    for (lv_class_one_search_index = 0; lv_class_one_search_index < DNP_CLASS_ZERO_ELEMENT_NUM; lv_class_one_search_index++)
    {
        if(((dnp_class_zero_element[lv_class_one_search_index] >> 8) & 0xff) == 0x28) continue;     //不处理模拟量输出

        for (lv_obj_search_index = 0; lv_obj_search_index < MAX_DNP_REQ_DO; lv_obj_search_index++)
        {
            if (dnp_class_zero_element[lv_class_one_search_index] == dnp_support_do[lv_obj_search_index].data_object)
            {
                DNP_DEBUG("dnp_class_zero_element[lv_class_one_search_index] = 0x%x, dnp_support_do[lv_obj_search_index].data_object = 0x%x", 
                    dnp_class_zero_element[lv_class_one_search_index], dnp_support_do[lv_obj_search_index].data_object
                    );

                dnp->dnp_req_do_stack[lv_obj_search_index].do_index = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
                dnp->dnp_req_do_stack[lv_obj_search_index].range_stop  = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop;
                dnp->dnp_req_do_stack[lv_obj_search_index].response_obj_header_lenth = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
                dnp->dnp_req_do_stack[lv_obj_search_index].request_qualifier = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_qualifier;
                dnp->dnp_req_do_stack[lv_obj_search_index].response_qualifier = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_qualifier;
                dnp->dnp_req_do_stack[lv_obj_search_index].real_priority = dnp_support_do[dnp->dnp_cur_process_do_index].priority;
                dnp->dnp_req_do_stack[lv_obj_search_index].request_flag = 1;
                if (first_index == -1) 
                {
                    lv_cur_process_do_index_temp = lv_obj_search_index;
                    first_index = 0;
                }
            }
        }
    }
    //复位classo请求标志位
    dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
    dnp->dnp_cur_process_do_index = lv_cur_process_do_index_temp;
    // lv_cur_process_do_index_temp = dnp->dnp_cur_process_do_index;
    // if (DNP_DO_NEED_PROCESS_FLAG == dnpCurrProcessDoOutStack(dnp))
    // {
        // if(lv_cur_process_do_index_temp != dnp->dnp_cur_process_do_index)//��ֹ����
        // {
            // // ���request_flag
            // if (DNP_CURR_DO_PROCESS_FINISH == dnp_support_do[dnp->dnp_cur_process_do_index].function(dnp))
            // {
               // // DNP_DEBUG("���ݶ���0x%04X�Ĵ����������", dnp_support_do[dnp->dnp_cur_process_do_index].data_object);
                // dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].request_flag = 0;
                // dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].end_flag = 0;
                // dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
                // return DNP_CURR_DO_PROCESS_FINISH;
            // }
            // else
            // {
                // return DNP_CURR_DO_PROCESSING;
            // }
        // }
    // }
 
    return DNP_CURR_DO_PROCESSING;//request_flag����0,��ʱ���ܷ���DNP_CURR_DO_PROCESS_FINISH,��ֹnp_cur_process_do_index[unit]==0xFF;
}

//--------------------------------------------------------------------
//   Function: processClassZero
//      Input: DNP *dnp
//     Output: void
//     Return: int:
//Description: ��ȡװ��IIN
//  MODIFYTIME                REASON
//--------------------------------------------------------------------
int processIinObject(DNP *dnp)
{
    Uint16 lv_iin=0;
    Uint8 lv_do_range_start,lv_do_range_end;
    Uint16 lv_data_offset = dnp->ap_len - 4;
    Uint16 new_objhdr_offset;
    int i;
    
    new_objhdr_offset = lv_data_offset;
    if(0x5001==dnp_support_do[dnp->dnp_cur_process_do_index].data_object)
    {
		lv_do_range_start = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].do_index;
        if(dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop>15)
            lv_do_range_end = 15;
        else
            lv_do_range_end = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop;
            
        for(i=lv_do_range_start;i<=lv_do_range_end;i++)
        {
            switch(i)
            {
                case 0:
                    if (dnp->dnp_broadcast_frame_flag&0x02) // Ӧ�ò��յ��㲥���ĵ���һ֡
                    {
                        lv_iin = IIN_L_ALLRTU; // ���յ���һ֡�㲥����
                    }
                    break;
                case 1:
                    if(dnp->class1_num)
                    {
                        lv_iin |= IIN_L_CLASS1;
                    }
                    break;
                case 2:
                    if(dnp->class2_num)
                    {
                        lv_iin |= IIN_L_CLASS2;
                    }
                    break;
                case 3:
                    if(dnp->class3_num)
                    {
                        lv_iin |= IIN_L_CLASS3;
                    }
                    break;
                case 4:
                    if (dnp->dnp_request_timesyn_flag == 1)
                    {
                        lv_iin |= IIN_L_SETTIME; 
                    }
                    break;
                case 5:
                    break;
                case 6:
                    break;
                case 7:
                    if (dnp->dnp_device_restart_flag == 1)
                    {
                        lv_iin |= IIN_L_RESTART; // �豸������־
                    }
                    break;
                case 8:
                    break;
                case 9:
                    break;
                case 10:
                    break;
                case 11:
                    if (dnp->buf_num < dnp->buf_size)
                        dnp->buffer_overflow = 0;
                    if(dnp->buffer_overflow)
                    {
                        lv_iin |= (IIN_H_OVERFLOW<<8);
                    }
                    break;
                case 12:
                    break;
                case 13:
                    break;
                case 14:
                    break; 
                default:
                    break;
            }
        }
        lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
        dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_iin&0xff;
        dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (lv_iin>>8)&0xff;
        
        dnp->ap_len = lv_data_offset + 4;
        dnpProcessDoObjHeader(dnp, new_objhdr_offset, lv_do_range_start, lv_do_range_end-lv_do_range_start+1);
        dnp->saved_ap_len = dnp->ap_len;
    }
    return DNP_SOE_CURR_FINISH;
}

// extern int printUnsolList(DNP *dnp);

//--------------------------------------------------------------------
//   Function: genrtClassRptFromList
//      Input: DNP *dnp:
//     Output: void
//     Return: int: 0:���ķ������
//Description: �����������Լ졢��λSOE����
//--------------------------------------------------------------------
int genrtClassRptFromList(DNP *dnp, Uint8 class, Uint8 type)
{
    DNP_TIME lv_soe_time;
    Uint16  lv_data_offset = dnp->ap_len - 4,dnp_index,new_objhdr_offset;
    Uint16  lv_do_num=0;
	Uint32  relative_time=0;
    struct timeval first_time_val;
    UNS_ITEM soe_item;
    Uint16 lv_event_num;
    struct LBNODE *node;
    PRESEND_ITEM lv_presend_item;
    Uint8 first_flag,lv_last_type;
    struct LBC* lbcp=dnp->event_list_buf;
    int ret,i, lv_factor,is_unsigned;
    Uint8 lv_grp=2,lv_var=0;
    int32 lv_analog_int;
    float lv_analog;
    Uint32 const *lv_p_data;
    ITEM_INFO *p_item_info;
	Uint8 index_cnt;
    
    new_objhdr_offset = lv_data_offset;
    lv_event_num = dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].range_stop;    
    // DNP_DEBUG("list_buf=%d,bi_chg=%d,ai_chg=%d\n",lbcp->buf_num,dnp->bi_chg_num,dnp->ai_chg_num);
    // printUnsolList(dnp);
    
    first_time_val.tv_sec = 0;
    first_time_val.tv_usec = 0;
    
    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
    first_flag = 1;
    lv_last_type = UNS_NULL_TYPE;
    node = lbcp->head;  
	
	if ((dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_qualifier & 0x30) == 0x20)   
	{
		index_cnt = 2;     
	}
	else
	{
		index_cnt = 1;      
	}
    
    for (i=0; i<3; i++)
    {
        dnp->class_in_buf[i] = 0;       
    }

    // printf("lv_event_num = %d \n" , lv_event_num);
    
    for(i=0;(i<lv_event_num)&&(node!=NULL);node=node->next)
    {      
        // printf("class = %d  node_class = %d type = %d node_type = %d", class, node->class, type, node->type);  
		if (class != 0xff)
		{			
			if ((class!=0)&&(class!=node->class))
			{
				continue;
			}
		}
        if ((type!=UNS_NULL_TYPE)&&(type!=node->type))
        {
            continue;
        }
        
        if (class)          //class1\class2\class3
        {
            if(node->type==UNS_SOE_TYPE)        
            {
                DNP_DEBUG("SOE >> %d", UNS_SOE_TYPE);
                lv_grp = 2;
                lv_var = Obj2DefVarTable[dnp->obj2_def_var];
            }
            else if(node->type==UNS_AI_TYPE)    
            {
                DNP_DEBUG("Aanlog over >> %d", UNS_AI_TYPE);
                lv_grp = 32;
                lv_var = Obj32DefVarTable[dnp->obj32_def_var];
            }
            else
            {
                DNP_DEBUG("class:%d,type:%d", class,type);
                // dnp->ap_len = new_objhdr_offset + 4; // NULL response
                return DNP_SOE_CURR_FINISH;
            }                        
        }
        else            //class0
        {
            lv_grp = (dnp_support_do[dnp->dnp_cur_process_do_index].data_object>>8)&0xff;
            lv_var = dnp_support_do[dnp->dnp_cur_process_do_index].data_object&0xff;
            if(lv_var==0)
            {
                 if(node->type==UNS_SOE_TYPE)
                 {
                    lv_var = Obj2DefVarTable[dnp->obj2_def_var];
                 }
                 else
                 {
                    lv_var = Obj32DefVarTable[dnp->obj32_def_var];
                 }
            }
        }
        
        memcpy(&soe_item,node->data,node->size);
        node->presend = 1;
        lv_presend_item.node = node;     
        addListBuf(dnp->sol_present_list_buf,&(lv_presend_item),0,0,sizeof(PRESEND_ITEM));  
        
        DNP_DEBUG("Index = %ld  type = %d SOE Level = %d Value = %d",   soe_item.index,
                                                                        soe_item.type,
                                                                        soe_item.class,
                                                                        soe_item.value);

        dnp_index = soe_item.index;  
        
        DNP_DEBUG("lv_last_type = %d", lv_last_type);
        
        if (node->type==UNS_SOE_TYPE)
        {
            if(lv_last_type==UNS_AI_TYPE)
            {
                dnpProcessDoObjHeader(dnp, new_objhdr_offset, 0, lv_do_num);    
                dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = 32;
                dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = Obj32DefVarTable[dnp->obj32_def_var];
                new_objhdr_offset = lv_data_offset;
                lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
                lv_do_num = 0;
                first_flag = 1;
            }
            lv_soe_time = dnpTimevalToMsTimeCal(soe_item.new_time_val);
            
			if (index_cnt == 2)
			{
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
			}
			else
			{
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
			}
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (soe_item.value<< 7);
            if (0x02 == lv_var)
            {
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[0];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[1];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[2];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[3];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[4];
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = lv_soe_time.ms[5];
            }
            else if (0x03 == lv_var)
            {
                if (0 == first_flag)
                {// ���ǵ�һ֡����ʱ���ж����ʱ��
                    relative_time = (soe_item.new_time_val.tv_sec-first_time_val.tv_sec)*1000
                                   + (soe_item.new_time_val.tv_usec-first_time_val.tv_usec)/1000; 
                    if (relative_time > 0xFFFF)  
                    {
                        // DNP_DEBUG("lv_do_num=%d\n", lv_do_num);
                        dnpProcessDoObjHeader(dnp, new_objhdr_offset, 0, lv_do_num); // ��������CTO
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = lv_grp;
                        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = lv_var;
                        lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
                        // lv_data_offset -= 3; // lv_data_offset-3ȥ�������������ֵ 
                    }                                  
                }
                // ��һ֡�������ʱ�����0xFFFF
                if ((first_flag)||(relative_time > 0xFFFF))
                {             
					if (index_cnt == 2)
						lv_data_offset -= 3;
					else
						lv_data_offset -= 2;
						
                    lv_data_offset -= dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
                    first_time_val = soe_item.new_time_val; // ���¿�ʼCTO
                    relative_time = 0;
                    processCtoTime(dnp, lv_data_offset, first_time_val);
                    lv_do_num = 0;
                    lv_data_offset += 10;
                    new_objhdr_offset = lv_data_offset;
                    lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
                    
					if (index_cnt == 2)
					{
						dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
						dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
					}
					else
					{
						dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
					}
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01 | (soe_item.value<< 7);
                }
                
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LSB(relative_time);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = MSB(relative_time);                    
            }
            first_flag = 0;
            lv_do_num++;
            i++;
        }
        else// if(node->type==UNS_AI_TYPE)
        {
            if(lv_last_type==UNS_SOE_TYPE)
            {
                dnpProcessDoObjHeader(dnp, new_objhdr_offset, 0, lv_do_num);   
                dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = 2;
                dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = Obj2DefVarTable[dnp->obj2_def_var];
                lv_do_num = 0;
                new_objhdr_offset = lv_data_offset;
                lv_data_offset += dnp->dnp_req_do_stack[dnp->dnp_cur_process_do_index].response_obj_header_lenth;
            }
            p_item_info = &(dnp_map[dnp->map_index].ai_item.item[dnp_index]);
            lv_factor = p_item_info->factor;
            ret = getAiAoValue(dnp, p_item_info, &lv_analog);
            DNP_DEBUG("dnp_index = %d  lv_analog = %f", dnp_index, lv_analog);

            if(ret==NORMAL_ERROR)
            {
                DNP_DEBUG("get Ai data error,index:%d",dnp_index);
                lv_analog = dnp->p_ai_map_rel[dnp_index].old_value;
            }
            else
            {
                dnp->p_ai_map_rel[dnp_index].old_value = lv_analog;
            }
            is_unsigned = judgeDescSign(p_item_info->p_signal_desc);
            if(is_unsigned)
                lv_analog_int = (Uint32)floor(lv_analog*lv_factor);     
            else
                lv_analog_int = (int32)floor(lv_analog*lv_factor);
            if (index_cnt == 2)
			{ 
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index>>8)&0xFF;
			}
			else
			{
				dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = (dnp_index)&0xFF;
			}
            dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;    

            DNP_DEBUG("dnp_index = %d  lv_analog_int = %ld", dnp_index, lv_analog_int);
            
            if (0x01 == lv_var)
            {          
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(lv_analog_int);
            }
            else if (0x02 == lv_var)
            {
                if (lv_analog_int < -32768)
                {
                    lv_analog_int = -32768;//��Сֵ
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;
                }
                else if (lv_analog_int > 32767)
                {
                    lv_analog_int = 32767;//���ֵ
                    dnp->dnp_send_data.send_data.data_object[lv_data_offset-1] |= 0x20;
                }                
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(lv_analog_int);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(lv_analog_int);
            }
            else if (0x05 == lv_var)
            {
                lv_p_data = (Uint32 const *)(&lv_analog);
                // dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = 0x01;
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LLSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNLSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LNMSB(*lv_p_data);
                dnp->dnp_send_data.send_data.data_object[lv_data_offset++] = LMSB(*lv_p_data);
            }
            else
            {
                dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_OBJ;
                DNP_DEBUG("��֧�ֵ����ݶ���0x%04X", lv_var);
                return DNP_CURR_DO_PROCESS_FINISH;
            }
            lv_do_num++;
            i++;
        }
        lv_last_type = node->type;
        if (lv_data_offset >= DNP_APDU_LEN - 4 - MAX_DO_LEN)
        {
            break;
        }
        dnp->class_in_buf[node->class-1]++;
    }
    
    if (i == 0)
    {
        // dnp->ap_len = new_objhdr_offset + 4; // NULL response
    }
    else
    {
        dnp->ap_len = lv_data_offset + 4; // 4��ʾac��fc��iin_l��iin_h
        dnpProcessDoObjHeader(dnp, new_objhdr_offset, 0, lv_do_num);   
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+0] = lv_grp;
        dnp->dnp_send_data.send_data.data_object[new_objhdr_offset+1] = lv_var;
    }
    dnp->saved_ap_len = dnp->ap_len;     
    
    if((i==lv_event_num)||(node==NULL))
        return DNP_SOE_CURR_FINISH;
    else
        return DNP_SOE_CURR_UNFINISH;
}


//--------------------------------------------------------------------
//   Function: processWriteTime
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; 
//Description: ����Ӧ�ò㹦���룺дIIN 0x5001����Ҫ֧���豸����λ��0������λ�ڽ��պ�������ʱ����0
// ModifyTime: 
//--------------------------------------------------------------------
int processWriteIin(DNP *dnp)
{
    Uint8  lv_app_count;
    Uint8  lv_request_qualifier;
    Uint8  lv_start,lv_end;
    Uint8  lv_val_l=0;//, lv_val_h=0;
    //Uint16 lv_val;
    
	lv_app_count = 2;
	
    lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    //ͨ���޶����жϱ��
    switch (lv_request_qualifier)
    {
        case 0x00:
        {
            lv_start = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            lv_end = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
            break;
        }
        case 0x01:
        {
            lv_start = (  (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
                        | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
            lv_app_count+=2;
            lv_end = (  (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count])
                      | (dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count+1]<<8) );
        	lv_app_count+=2;
        	break;
        }
        default:
        {
        	DNP_DEBUG("дIIN֧�ֵ�qualifier����:0x00��0x01,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
        	dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
        	return NORMAL_SUCCESS;
        }
    }
    
    if(dnp->dnp_rcv_data.length==0x10)
    {
        lv_val_l = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    }
    else if(dnp->dnp_rcv_data.length==0x11)
    {
        lv_val_l = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
        // lv_val_h = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    }
    
    //�˴�ֻ֧�ִ���IIN���ֽ�bit7��0�����յı��ı�����00������Ҳ��Ϊ01�� 07 07 00
    if( (lv_start==lv_end)&&(lv_start==7) )
    	if(lv_val_l==0)
    		dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_RESTART);

    //������豸����λΪ0���������־
    if( (dnp->dnp_send_data.send_data.iin_l&IIN_L_RESTART)==0 )
        dnp->dnp_device_restart_flag = 0;
             
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: processWriteRecordTime
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; 
//Description: ����Ӧ�ò㹦���룺д��ʱ0x3203
// ModifyTime: 
//--------------------------------------------------------------------
#if 1
int processWriteRecordTime(DNP *dnp)
{
    Uint8  lv_app_count;
    Uint8  lv_request_qualifier;
    DNP_TIME lv_master_dnp_ms_time;
    struct timeval receive_timeval,sys_timeval,write_timeval, sys_timeval_end;
    unsigned long long lv_time;
    time_t diff_sec, diff_usec;
    
    // 如果record_time_flag为0，说明还没有收到RECORD_CURRENT_TIME命令，直接返回
    if(dnp->record_time_flag==0)
    {
        DNP_DEBUG("Have not got cmd RECORD_CURRENT_TIME");
        return NORMAL_SUCCESS;
    }
    dnp->record_time_flag = 0;
    
    lv_app_count = 2;
    
    // 获取请求 qualifier
    lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    switch (lv_request_qualifier)
    {
        case 0x00:
        case 0x08:
        {
            lv_app_count += 2;
            break;
        }
        case 0x01:
        {
            lv_app_count += 4;
            break;
        }
        case 0x07:
        {
            lv_app_count++;
            break;
        }
        default:
        {
            DNP_DEBUG("��ʱ֧�ֵ�qualifier����:0x00��0x01��0x07��0x08,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            return NORMAL_SUCCESS;
        }
    }
    
    lv_master_dnp_ms_time.ms[0] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[1] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[2] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[3] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[4] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[5] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    
    receive_timeval = dnpMsTimeToTimevalCal(lv_master_dnp_ms_time);
    // printf("receive_timeval : [sec: %lu  usec: %lu]  \n", receive_timeval.tv_sec, receive_timeval.tv_usec);	
    gettimeofday(&sys_timeval,NULL);
    
    log_trace("set_time_enable: %d std_time_src: %d", *(pDnp30->p_extern_set_time_enable), pDnp30->std_time_src);
    if ((*(pDnp30->p_extern_set_time_enable)&0x01) && (pDnp30->std_time_src&0x01))
    {
        // long int loop = 1000;
        // struct timespec tpstart;
        // struct timespec tpend;
        // struct timespec tpstart1;
        // struct timespec tpend1;
		// struct timeval tv_local;
        // long long timedif1, timedif2;

        // #define MILLION 1000000

        // struct timeval tv1, tv2;
        // clock_gettime(CLOCK_MONOTONIC, &tpstart1);
        // clock_gettime(CLOCK_MONOTONIC, &tpend1);
        // gettimeofday(&tv1, NULL);
        // gettimeofday(&tv2, NULL);
        // timedif1 = MILLION*(tpstart1.tv_sec-tpend1.tv_sec)+((tpstart1.tv_nsec-tpend1.tv_nsec)/1000);
        // fprintf(stdout, "Tdiff1 %ld us\n", timedif1);

        // clock_gettime(CLOCK_MONOTONIC, &tpstart);
		// gettimeofday(&tv_local,NULL);

        // struct timeval tv1, tv2;
        // gettimeofday(&tv1, NULL);

#if 1
        lv_time = (unsigned long long)( receive_timeval.tv_sec + (sys_timeval.tv_sec - dnp->record_time_val.tv_sec) )*1000
            + ( receive_timeval.tv_usec + (sys_timeval.tv_usec - dnp->record_time_val.tv_usec) )/1000;  
        lv_time += DNP_TIME_DELAY_STABILE;
#else
        lv_time = (unsigned long long)( receive_timeval.tv_sec)*1000 + ( receive_timeval.tv_usec)/1000;     //ms
#endif
        // if(pDnp30->sync_time_compensate == 0)
        // {
        //     lv_time += DNP_TIME_DELAY_STABILE;
        // }
        // else
        // {
        //     lv_time += pDnp30->sync_time_compensate;
        // }
        lv_time *= 1000;
        // printf("lv_time : %llu  \n", lv_time);

        write_timeval.tv_sec = lv_time/1000000;
        write_timeval.tv_usec = lv_time%1000000;

        gettimeofday(&sys_timeval,NULL);
        // printf("current system clock before write : [sec: %lu  usec: %lu]  \n", sys_timeval.tv_sec, sys_timeval.tv_usec);

        log_trace("write_timeval : [sec: %lu  usec: %lu]  \n", write_timeval.tv_sec, write_timeval.tv_usec);

        ioctl(htm1_fd, SET_TIME_COMM_TT, &write_timeval);
        setSysTimeWithExternTime(&write_timeval);   //写时间到系统

        gettimeofday(&sys_timeval,NULL);
        // printf("current system clock aften write : [sec: %lu  usec: %lu]  \n", sys_timeval.tv_sec, sys_timeval.tv_usec);

        // clock_gettime(CLOCK_MONOTONIC, &tpend);
        // gettimeofday(&tv2, NULL);
        // printf("diff sec[%d] \n",labs(tv1.tv_sec-tv2.tv_sec));
        // timedif2 = (MILLION*(labs(tv1.tv_sec-tv2.tv_sec)))+((labs(tv1.tv_usec-tv2.tv_usec)));  

        // fprintf(stdout, "Tdiff2 %lld us\n", timedif2 - timedif1);
        
        // sync_time_to_standby(lv_time);  //同步时间到备机

        pDnp30->set_time_count++;
        writeOutVarVal(&(pDnp30->set_time_count));

        dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_SETTIME);
        dnp->dnp_recieve_timesyn_flag = 1;
        dnp->dnp_request_timesyn_flag = 0;
        dnp->dnp_request_timesyn_cnt = 0;
        dnp->timesyn_interval_cnt = dnp->time_synch_interval*1000/TIMER_MS + 1;
    }
    else
    {
        DNP_DEBUG("Time synchronization failed! Extern_set_time_enable should be true!");
    }
    return NORMAL_SUCCESS;
}
#endif

#if 0
int processWriteRecordTime(DNP *dnp)
{
    Uint8  lv_app_count;
    Uint8  lv_request_qualifier;
    DNP_TIME lv_master_dnp_ms_time;
    struct timeval receive_timeval,sys_timeval,write_timeval;
    unsigned long long lv_time;
    
    if(dnp->record_time_flag==0)
    {
        DNP_DEBUG("Have not got cmd RECORD_CURRENT_TIME");
        return NORMAL_SUCCESS;
    }
    dnp->record_time_flag = 0;
    
    lv_app_count = 2;
    
    lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    switch (lv_request_qualifier)
    {
        case 0x00:
        case 0x08:
        {
            lv_app_count += 2;
            break;
        }
        case 0x01:
        {
            lv_app_count += 4;
            break;
        }
        case 0x07:
        {
            lv_app_count++;
            break;
        }
        default:
        {
            DNP_DEBUG("对时支持的qualifier包括:0x00、0x01、0x07、0x08,目前不支持qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            return NORMAL_SUCCESS;
        }
    }
    
    lv_master_dnp_ms_time.ms[0] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[1] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[2] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[3] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[4] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[5] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    
    receive_timeval = dnpMsTimeToTimevalCal(lv_master_dnp_ms_time);
    printf("master raw clock sec[%ld] usec[%ld] \n", receive_timeval.tv_sec, receive_timeval.tv_usec);
    
    // 取出当前系统时间
    gettimeofday(&sys_timeval,NULL);	
    printf("cur system clock >> sec[%ld] usec[%ld] \n", sys_timeval.tv_sec, sys_timeval.tv_usec);		
    
    //写入时间=接受的6字节时间+ ( 当前时间-接收第一字节时间 ) + 固有延时

    printf("[ sys_timeval clock sec(%ld) usec(%ld) ]  [ record_time sec(%ld) usec(%ld) ] \n",
        sys_timeval.tv_sec,
        sys_timeval.tv_usec,
        dnp->record_time_val.tv_sec,
        dnp->record_time_val.tv_usec
    );

    lv_time = (unsigned long long)( receive_timeval.tv_sec + (sys_timeval.tv_sec - dnp->record_time_val.tv_sec) )*1000
            + ( receive_timeval.tv_usec + (sys_timeval.tv_usec - dnp->record_time_val.tv_usec) )/1000;

    // lv_time = lv_time + DNP_TIME_DELAY_STABILE;
    lv_time *= 1000;
    write_timeval.tv_sec = lv_time/1000000;
    write_timeval.tv_usec = lv_time%1000000;

    // 设置系统时间：差分B码、光B码、1588、SNTP无效时，自动允许dnp或者103对时（同时对时间隔不为0）
    // 设置时间时，不判time_synch_interval
    if (*(pDnp30->p_extern_set_time_enable)&0x01)
    {
        printf("write clock sec[%ld] usec[%ld] \n", write_timeval.tv_sec, write_timeval.tv_usec);
        
        gettimeofday(&sys_timeval,NULL);
        setSysTimeWithExternTime(&write_timeval);

        printf("diffclock >> sec[%ld] usec[%ld] \n", labs(sys_timeval.tv_sec - write_timeval.tv_sec), labs(sys_timeval.tv_usec - write_timeval.tv_usec));

        pDnp30->set_time_count++;
        writeOutVarVal(&(pDnp30->set_time_count));
        sync_time_to_standby(lv_time);  //同步时间到备机
        //清除INN低字节bit4
        dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_SETTIME);
        dnp->dnp_recieve_timesyn_flag = 1;
        dnp->dnp_request_timesyn_flag = 0;
        dnp->timesyn_interval_cnt = dnp->time_synch_interval*1000/TIMER_MS + 1;
    }
    else
    {
        DNP_DEBUG("Time synchronization failed! Extern_set_time_enable should be true!");
    }
    
    return NORMAL_SUCCESS;
}
#endif


//--------------------------------------------------------------------
//   Function: processWriteTime
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; 
//Description: ����Ӧ�ò㹦���룺д��ʱ0x3201
// ModifyTime: 
//--------------------------------------------------------------------
int processWriteTime(DNP *dnp)
{
    Uint8  lv_app_count;
    Uint8  lv_request_qualifier;
    DNP_TIME lv_master_dnp_ms_time;
    struct timeval receive_timeval,sys_timeval,write_timeval;
    unsigned long long lv_time;

    time_t diff_sec, diff_usec;

    lv_app_count = 2;
    
    lv_request_qualifier = dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    switch (lv_request_qualifier)
    {
        case 0x00:
        case 0x08:
        {
            lv_app_count += 2;
            break;
        }
        case 0x01:
        {
            lv_app_count += 4;
            break;
        }
        case 0x07:
        {
            lv_app_count++;
            break;
        }
        default:
        {
            DNP_DEBUG("��ʱ֧�ֵ�qualifier����:0x00��0x01��0x07��0x08,Ŀǰ��֧��qualifier: 0x%02X", lv_request_qualifier);
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            return NORMAL_SUCCESS;
        }
    }
    
    lv_master_dnp_ms_time.ms[0] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[1] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[2] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[3] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[4] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    lv_master_dnp_ms_time.ms[5] =  dnp->dnp_rcv_data.rcv_data.struct_data.data_object[lv_app_count++];
    

#if 1
    receive_timeval = dnpMsTimeToTimevalCal(lv_master_dnp_ms_time);

    //printf("receive_timeval sec[%ld] usec[%ld] \n", receive_timeval.tv_sec, receive_timeval.tv_usec);
    
    gettimeofday(&sys_timeval,NULL);	
    //printf("Enter clock >> sec[%d] usec[%d] \n", sys_timeval.tv_sec, sys_timeval.tv_usec);
    

    //时间计算: 请求时间+处理延时	
#if 0
    lv_time = (unsigned long long)( receive_timeval.tv_sec + (sys_timeval.tv_sec - dnp->dnp_enter_main_process_time.tv_sec) )*1000
            + ( receive_timeval.tv_usec + (sys_timeval.tv_usec - dnp->dnp_enter_main_process_time.tv_usec) )/1000;
#else
    lv_time = (unsigned long long)( receive_timeval.tv_sec )*1000 + ( receive_timeval.tv_usec )/1000;  
#endif

    // lv_time = lv_time + DNP_TIME_DELAY_STABILE;

    //输出diff值
    // (receive_timeval.tv_sec > sys_timeval.tv_sec) ? (diff_sec = receive_timeval.tv_sec - sys_timeval.tv_sec) : 
    //                                                 (diff_sec = sys_timeval.tv_sec - receive_timeval.tv_sec);   

    // receive_timeval.tv_usec *= 1000;
    // (receive_timeval.tv_usec > sys_timeval.tv_usec) ? (diff_usec = receive_timeval.tv_usec - sys_timeval.tv_usec) : 
    //                                                   (diff_usec = sys_timeval.tv_usec - receive_timeval.tv_usec); 

    // pDnp30->diff_time = (diff_sec * 1000 + diff_usec / 1000);
    // DNP_DEBUG("diff_time[%ld]", pDnp30->diff_time);
    // printf("diff_sec[%ld] diff_usec[%ld]  >> diff_time[%ld] \n",diff_sec, diff_usec, pDnp30->diff_time);
    // writeOutVarVal(&pDnp30->diff_time);



    lv_time -= (28800 * 1000);
    lv_time *= 1000;
    write_timeval.tv_sec = lv_time/1000000;
    write_timeval.tv_usec = lv_time%1000000;
    
    if ((*(pDnp30->p_extern_set_time_enable)&0x01) && (pDnp30->std_time_src&0x01))
    {
        // printf("write clock sec[%ld] usec[%ld] \n", write_timeval.tv_sec, write_timeval.tv_usec);
        
        gettimeofday(&sys_timeval,NULL);
        ioctl(htm1_fd, SET_TIME_COMM_TT, &write_timeval);
        setSysTimeWithExternTime(&write_timeval);

        // printf("diffclock >> sec[%ld] usec[%ld] \n", labs(sys_timeval.tv_sec - write_timeval.tv_sec), labs(sys_timeval.tv_usec - write_timeval.tv_usec));

        pDnp30->set_time_count++;
        writeOutVarVal(&(pDnp30->set_time_count));


        sync_time_to_standby(lv_time);  //同步时间到备机
        //清除INN低字节bit4
        dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_SETTIME);
        dnp->dnp_recieve_timesyn_flag = 1;
        dnp->dnp_request_timesyn_flag = 0;
        dnp->timesyn_interval_cnt = dnp->time_synch_interval*1000/TIMER_MS + 1;


        // setSysTimeWithExternTime(&write_timeval);
        // pDnp30->set_time_count++;
        // writeOutVarVal(&(pDnp30->set_time_count));
        // dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_SETTIME);
        // dnp->dnp_recieve_timesyn_flag = 1;
        // dnp->dnp_request_timesyn_flag = 0;
        // dnp->dnp_request_timesyn_cnt = 0;
        // dnp->timesyn_interval_cnt = dnp->time_synch_interval*1000/TIMER_MS + 1;
    }
    else
    {
        DNP_DEBUG("Time synchronization failed! Extern_set_time_enable should be true!");
//        dnp->dnp_send_data.send_data.iin_l |= IIN_L_NOACCESS;
    }
    
    gettimeofday(&sys_timeval,NULL);	
    // printf("Exit clock >> sec[%d] usec[%d] \n", sys_timeval.tv_sec, sys_timeval.tv_usec);

    return NORMAL_SUCCESS;
#endif
}




//--------------------------------------------------------------------
//   Function: processCtoTime
//      Input: DNP *dnp
//     Output: void
//     Return: int:  0:�ɹ����߲�ʶ�����롢����; 
//Description: CTOʱ���������binary input change with relative time
// ModifyTime: 
//--------------------------------------------------------------------
int processCtoTime(DNP *dnp, const Uint16 fv_start_offset, const struct timeval first_time_val)
{
    DNP_TIME lv_soe_time;
    
    lv_soe_time = dnpTimevalToMsTimeCal(first_time_val);
    
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+0] = 0x33;
    
    if (dnp->dnp_recieve_timesyn_flag == 1)
    {
        dnp->dnp_send_data.send_data.data_object[fv_start_offset+1] = 0x01; // �����Թ�ʱ
    }
    else
    {
        dnp->dnp_send_data.send_data.data_object[fv_start_offset+1] = 0x02;
    }
    
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+2] = 0x07;
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+3] = 0x01;
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+4] = lv_soe_time.ms[0];
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+5] = lv_soe_time.ms[1];
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+6] = lv_soe_time.ms[2];
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+7] = lv_soe_time.ms[3];
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+8] = lv_soe_time.ms[4];
    dnp->dnp_send_data.send_data.data_object[fv_start_offset+9] = lv_soe_time.ms[5];
    
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: dnpTimevalToMsTimeCal
//      Input: struct timeval fv_timeval
//     Output: void
//     Return: DNP_TIME
//Description: timeval�����1970��1��1�յ�ms���໥ת��
// ModifyTime    Reason
//--------------------------------------------------------------------
DNP_TIME dnpTimevalToMsTimeCal(struct timeval fv_timeval)
{
    struct timeval fv_p_timeval;
	DNP_TIME dnp_time_tmp;
    unsigned long long lv_tmp;
    int i;	

    fv_p_timeval = fv_timeval;
    fv_p_timeval.tv_sec -= pDnp30->time_zone_total_second;

    lv_tmp = (unsigned long long)fv_p_timeval.tv_sec*1000;
    lv_tmp = lv_tmp+fv_p_timeval.tv_usec/1000;

    for(i=0;i<6;i++)
    {
        dnp_time_tmp.ms[i] = (lv_tmp>>(i*8))&0xFF;
    }
    return dnp_time_tmp;
}

//--------------------------------------------------------------------
//   Function: dnpMsTimeToTimevalCal
//      Input: DNP_TIME dnp_timel
//     Output: void
//     Return: struct timeval
//Description: timeval�����1970��1��1�յ�ms���໥ת��
// ModifyTime    Reason
//--------------------------------------------------------------------
struct timeval dnpMsTimeToTimevalCal(DNP_TIME dnp_time)
{
    struct timeval fv_p_timeval;
    DNP_TIME dnp_time_tmp;
    unsigned long long lv_tmp=0;
    int i;	

    dnp_time_tmp = dnp_time;

    for(i=0;i<6;i++)
    {
        lv_tmp |= ((unsigned long long)(dnp_time_tmp.ms[i]))<<(i*8);
    }

   // printf("[F: %s L: %d] lv_tmp[%lld] \n", __FILE__, __LINE__, lv_tmp);

    fv_p_timeval.tv_sec = lv_tmp/1000;
    fv_p_timeval.tv_sec += pDnp30->time_zone_total_second;
    fv_p_timeval.tv_usec = (lv_tmp%1000) * 1000;    
	
    return fv_p_timeval;
}

//--------------------------------------------------------------------
//   Function: dnpAnaValToIntWithPoint
//      Input: IN_VALUE * p_in_value:������ֵ��ָ��
//             DESCRIPTION *p_signal_desc:���ݵ�����\�����ʽ
//             Uint8 factor:ϵ��
//     Output: void
//     Return: int32: ת�����
//Description: ��ģ����ת����int32�͹�DNP����,���ݹ̶�����,��С����fractλ;
//             ���ַ�������,�̶�����4���ֽ�,��������
// ModifyTime    Reason
//--------------------------------------------------------------------
float dnpAnaValToIntWithPoint(IN_VALUE *p_in_value, DESCRIPTION *p_signal_desc)
{
    float lv_value=0.0;
	int local_int_value=0;
	double local_double_value=0;

	if( (p_signal_desc==NULL) || (p_in_value==NULL) )
	{
        DNP_DEBUG("p_signal_desc or p_in_value is NULL!");
		return NORMAL_SUCCESS;
	}
    int is_unsigned;
    
    is_unsigned = judgeDescSign(p_signal_desc);
	
    if( (p_signal_desc->type==SOE_TYPE) 
     || (p_signal_desc->type==BITS_TYPE) 
	 || (p_signal_desc->type==INT8_TYPE) 
	 || (p_signal_desc->type==INT16_TYPE) 
	 || (p_signal_desc->type==INT32_TYPE) )
	{
        if ((p_signal_desc->type == SOE_TYPE) || (p_signal_desc->type == BITS_TYPE))
        {
            local_int_value = (Uint8)(p_in_value->c_value) & 0x01;
        }
		else if(p_signal_desc->type == INT8_TYPE)
		{
			if(is_unsigned)
				local_int_value = (Uint32)(p_in_value->c_value);
			else
				local_int_value = (int32)(p_in_value->c_value);
		}
		else if(p_signal_desc->type == INT16_TYPE)
		{
			if(is_unsigned )
				local_int_value = (Uint32)(p_in_value->i_value);
			else
				local_int_value = (int32)(p_in_value->i_value);
		}
		else if(p_signal_desc->type == INT32_TYPE)
		{
			if(is_unsigned)
				local_int_value = (Uint32)(p_in_value->l_value);
			else
				local_int_value = (int32)(p_in_value->l_value);
		}
		else
			local_int_value = 0;
	
		if(p_signal_desc->config.d_float.norm && p_signal_desc->config.d_float.prm)
		{
			local_double_value = local_int_value;
			local_double_value = local_double_value*p_signal_desc->config.d_float.norm/p_signal_desc->config.d_float.prm;
			if( strcmp(p_signal_desc->unit,mS_str)==0 )
				local_double_value /= 1000.0;
			lv_value = local_double_value;
		}
		else
		{
			lv_value = local_int_value;
		}
	}
	else if( p_signal_desc->type==FLOAT_TYPE )
	{
        local_double_value = p_in_value->f_value;
       // DNP_DEBUG("before >>  F: %s L: %d local_double_value[%f] \n", __FILE__, __LINE__, local_double_value);
		if( strcmp(p_signal_desc->unit,mS_str)==0 )
			local_double_value /= 1000.0;
        if(p_signal_desc->config.d_float.norm && p_signal_desc->config.d_float.prm)
        {
            local_double_value = local_double_value*p_signal_desc->config.d_float.norm/p_signal_desc->config.d_float.prm;
        }
       // DNP_DEBUG("After >>  F: %s L: %d local_double_value[%f] \n", __FILE__, __LINE__, local_double_value);
        lv_value = local_double_value;
	}
	else 
	{
        DNP_DEBUG("p_signal_desc->type is unknown!:%u",p_signal_desc->type);
		return NORMAL_SUCCESS;
	}

    return lv_value;
}

//--------------------------------------------------------------------
//   Function: dnpSetValToIntWithPoint
//      Input: double *p_local_double_value:������ֵ��ָ��
//             DESCRIPTION *p_signal_desc:���ݵ�����\�����ʽ
//     Output: void
//     Return: float: ת�����
//Description: ����ֵת����float�͹�DNP����,���ݹ̶�����,��fract
// ModifyTime    Reason
//--------------------------------------------------------------------
float dnpSetValToIntWithPoint(double *p_local_double_value, DESCRIPTION *p_signal_desc)
{
    float lv_value;
    Uint32 lv_mid_value=0;
    int   j;
    double local_double_value=0;
    char *p_char_value=NULL;

	if( (p_signal_desc==NULL) || (p_local_double_value==NULL) )
	{
        DNP_DEBUG("p_signal_desc or p_local_double_value is NULL!");
		return NORMAL_SUCCESS;
	}        

    p_char_value = (char *)p_local_double_value;
    local_double_value = *p_local_double_value;
    
    if( strcmp(p_signal_desc->unit,mS_str)==0 )
		local_double_value /= 1000.0;
        
    if( (p_signal_desc->type==BITS_TYPE) 
     || (p_signal_desc->type==INT8_TYPE) 
     || (p_signal_desc->type==INT16_TYPE)
     || (p_signal_desc->type==INT32_TYPE) 
     || (p_signal_desc->type==NET_ADDR_TYPE) )
    {
        if(p_signal_desc->type==NET_ADDR_TYPE)
        {
            lv_mid_value = (Uint32)local_double_value;
            lv_value = (float)((lv_mid_value&0xFFFFFFFF));       // ����IP��ַ��Uint32���ͻᶪʧһ������ֵ           
        }
        else
        {      
            lv_value = local_double_value;
        }
    }
    else if( p_signal_desc->type==FLOAT_TYPE )
    {
        lv_value = local_double_value;
    }
    else if( p_signal_desc->type==STRING_TYPE )
    {
        lv_value = 0;
        for(j=0;j<4;j++)   // ���ַ�������,�̶�����4���ֽ�,��������
        {
            if (p_char_value[j] == '\0')
                break;
            lv_value += ( p_char_value[j]<<(j*8) );
        }
    }
    else if( (p_signal_desc->type==INT32_LIST_TYPE)
          || (p_signal_desc->type==FLOAT_LIST_TYPE)
          || (p_signal_desc->type==STRING_LIST_TYPE)
          || (p_signal_desc->type==BIT_LIST_TYPE) ) 
    {
        lv_value = *p_local_double_value;
    }
    else 
    {
        DNP_DEBUG("p_signal_desc->type is unknown");
        lv_value = 0.0;
    }

    return lv_value;
}


//======================================================
//���Ĵ�����غ���
//======================================================

//--------------------------------------------------------------------
//   Function: dnpCrcCheckAndErase
//      Input: const unsigned char *fv_p_data:���ݵ���ʼ��ַ
//             unsigned char fv_length:���ݵĳ���
//     Output: unsigned char *fv_p_dest:�û�����
//     Return: int:�û����ݳ���
//Description: �����ձ��ĵ�CRC����ȷ�ԣ���ȥ��
// ModifyTime       Reason
//--------------------------------------------------------------------
int dnpCrcCheckAndErase(unsigned char *fv_p_dst, const unsigned char *fv_p_src)
{
    Uint16 i;
    Uint16 lv_crc;
    Uint8 lv_data_length = 0;
    size_t lv_dnp_length_frame;

    //原始数据和目标数据必须都不为空
	if (    (NULL == fv_p_src) 
         || (NULL == fv_p_dst) )
    {
        return -1;
    }
    

    lv_dnp_length_frame = fv_p_src[2];
    //判断帧长度是都在合理范围内【5<=len<=255】
    if (    (lv_dnp_length_frame > (Uint8)MAX_DNP_DATA_LEN)
         || (lv_dnp_length_frame < (Uint8)5)  )
    {
		DNP_DEBUG("crc check err 1");
		return -1;
    }

    //计算链路层crc校验码
    lv_crc = crcCal(fv_p_src, 8);
    if (    ((lv_crc&0xFF) != fv_p_src[8]) 
         || (((lv_crc>>8)&0xFF) != fv_p_src[9]) )
    {
		DNP_DEBUG("crc check err 2");
		return -1;
    }
    else
    {
        //循环复制原始数据链路层除了帧头、长度以外的数据【控制字、目标地址、源地址】
        for (i = 3; i < (Uint16)8; i++)
        {
            fv_p_dst[lv_data_length++] = fv_p_src[i];
        }
        lv_dnp_length_frame -= 5;
        fv_p_src += 10;
    }
    //从原始数据中遍历出用户数据，这里只处理一个完整的数据块，一个数据块16个字节
    while (lv_dnp_length_frame > (Uint8)15)
    {
        lv_crc = crcCal(fv_p_src, 16);
        if (    ((lv_crc&0xFF) != fv_p_src[16]) 
             || (((lv_crc>>8)&0xFF) != fv_p_src[17]) )
        {
            return -1;
        }
        else
        {
            for (i = 0; i < (Uint16)16; i++)
            {
                fv_p_dst[lv_data_length++] = fv_p_src[i];
            }
            lv_dnp_length_frame -= 16;
            fv_p_src += 18;
        }
    }

    //如果剩余报文长度不为0，则还有不满一个块的数据
    if (0 != lv_dnp_length_frame)
    {
        lv_crc = crcCal(fv_p_src, lv_dnp_length_frame);
        if (    ((lv_crc&0xFF) != fv_p_src[lv_dnp_length_frame]) 
             || (((lv_crc>>8)&0xFF) != fv_p_src[lv_dnp_length_frame + 1]) )
        {
			DNP_DEBUG("crc check err 3");
			return -1;
        }
        else
        {
            for (i = 0; i < lv_dnp_length_frame; i++)
            {
                fv_p_dst[lv_data_length++] = fv_p_src[i];
            }
        }
    }

    //以上代码从下行报文中提取出了链路层控制字、目的地址、源地址、用户数据信息
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: crcCal
//      Input: const unsigned char *fv_ptr:����CRC���ݵ���ʼ��ַ
//             unsigned char fv_length:����CRC���ݵĳ���
//     Output: void
//     Return: unsigned short:����CRC���ݵĳ���
//Description: �����CRC,
//             �������ݵĴӵ�λ����λ,�������ݴӵ�һ������,����ʽ������������
// ModifyTime       Reason
//--------------------------------------------------------------------
unsigned short crcCal(const unsigned char *fv_ptr, unsigned char fv_length)
{
    //DNP_CRC_TABLE
    const unsigned short const_crc_tab[256] =
    {
        0x0000, 0x365E, 0x6CBC, 0x5AE2, 0xD978, 0xEF26, 0xB5C4, 0x839A,
        0xFF89, 0xC9D7, 0x9335, 0xA56B, 0x26F1, 0x10AF, 0x4A4D, 0x7C13,
        0xB26B, 0x8435, 0xDED7, 0xE889, 0x6B13, 0x5D4D, 0x07AF, 0x31F1,
        0x4DE2, 0x7BBC, 0x215E, 0x1700, 0x949A, 0xA2C4, 0xF826, 0xCE78,
        0x29AF, 0x1FF1, 0x4513, 0x734D, 0xF0D7, 0xC689, 0x9C6B, 0xAA35,
        0xD626, 0xE078, 0xBA9A, 0x8CC4, 0x0F5E, 0x3900, 0x63E2, 0x55BC,
        0x9BC4, 0xAD9A, 0xF778, 0xC126, 0x42BC, 0x74E2, 0x2E00, 0x185E,
        0x644D, 0x5213, 0x08F1, 0x3EAF, 0xBD35, 0x8B6B, 0xD189, 0xE7D7,
        0x535E, 0x6500, 0x3FE2, 0x09BC, 0x8A26, 0xBC78, 0xE69A, 0xD0C4,
        0xACD7, 0x9A89, 0xC06B, 0xF635, 0x75AF, 0x43F1, 0x1913, 0x2F4D,
        0xE135, 0xD76B, 0x8D89, 0xBBD7, 0x384D, 0x0E13, 0x54F1, 0x62AF,
        0x1EBC, 0x28E2, 0x7200, 0x445E, 0xC7C4, 0xF19A, 0xAB78, 0x9D26,
        0x7AF1, 0x4CAF, 0x164D, 0x2013, 0xA389, 0x95D7, 0xCF35, 0xF96B,
        0x8578, 0xB326, 0xE9C4, 0xDF9A, 0x5C00, 0x6A5E, 0x30BC, 0x06E2,
        0xC89A, 0xFEC4, 0xA426, 0x9278, 0x11E2, 0x27BC, 0x7D5E, 0x4B00,
        0x3713, 0x014D, 0x5BAF, 0x6DF1, 0xEE6B, 0xD835, 0x82D7, 0xB489,
        0xA6BC, 0x90E2, 0xCA00, 0xFC5E, 0x7FC4, 0x499A, 0x1378, 0x2526,
        0x5935, 0x6F6B, 0x3589, 0x03D7, 0x804D, 0xB613, 0xECF1, 0xDAAF,
        0x14D7, 0x2289, 0x786B, 0x4E35, 0xCDAF, 0xFBF1, 0xA113, 0x974D,
        0xEB5E, 0xDD00, 0x87E2, 0xB1BC, 0x3226, 0x0478, 0x5E9A, 0x68C4,
        0x8F13, 0xB94D, 0xE3AF, 0xD5F1, 0x566B, 0x6035, 0x3AD7, 0x0C89,
        0x709A, 0x46C4, 0x1C26, 0x2A78, 0xA9E2, 0x9FBC, 0xC55E, 0xF300,
        0x3D78, 0x0B26, 0x51C4, 0x679A, 0xE400, 0xD25E, 0x88BC, 0xBEE2,
        0xC2F1, 0xF4AF, 0xAE4D, 0x9813, 0x1B89, 0x2DD7, 0x7735, 0x416B,
        0xF5E2, 0xC3BC, 0x995E, 0xAF00, 0x2C9A, 0x1AC4, 0x4026, 0x7678,
        0x0A6B, 0x3C35, 0x66D7, 0x5089, 0xD313, 0xE54D, 0xBFAF, 0x89F1,
        0x4789, 0x71D7, 0x2B35, 0x1D6B, 0x9EF1, 0xA8AF, 0xF24D, 0xC413,
        0xB800, 0x8E5E, 0xD4BC, 0xE2E2, 0x6178, 0x5726, 0x0DC4, 0x3B9A,
        0xDC4D, 0xEA13, 0xB0F1, 0x86AF, 0x0535, 0x336B, 0x6989, 0x5FD7,
        0x23C4, 0x159A, 0x4F78, 0x7926, 0xFABC, 0xCCE2, 0x9600, 0xA05E,
        0x6E26, 0x5878, 0x029A, 0x34C4, 0xB75E, 0x8100, 0xDBE2, 0xEDBC,
        0x91AF, 0xA7F1, 0xFD13, 0xCB4D, 0x48D7, 0x7E89, 0x246B, 0x1235
    };

    unsigned char   i;
    unsigned char   lv_index;
    unsigned short lv_crc;

    //���ݴ�ǰ�������ʽ�������ν���
    //CRCҲ�Ǵ�ÿ�����ݵ����λ�����λ,����ʽ�������ν���,����λ�ں�,��λ��ǰ
    lv_crc = 0;
    for (i = 0; i < fv_length; i++)
    {
        lv_index = (lv_crc&0xff) ^ fv_ptr[i];//ԭ���������ƽ����ݵ����,�õ��������ĸ�λ,�������Ƴ���8λ����
        lv_crc = (((lv_crc>>8)&0xff) ^ const_crc_tab[lv_index]);//crc_tab[lv_index]Ϊ�Ƴ���8λ���ݵõ�������,
                                                                     //��������ԭ�����ĵ�8λ���õ��µ�����
    }

    lv_crc = 0xFFFF - lv_crc;//CRCȡ��

    return lv_crc;
}

//--------------------------------------------------------------------
//   Function: dnpSendingData
//      Input:DNP *dnp:
//     Output: void
//     Return: int:
//Description: 设置应用层控制字和内部状态字IIN
//--------------------------------------------------------------------
int dnpSendAppData(DNP *dnp, Uint8 fv_app_code)
{
    //Parameter check
    if ((dnp==NULL) || (dnp->active==0))
    {
        DNP_DEBUG("invalid data, connetion may be interrupted!");
        return -1;
    }    

    /*检查是否是广播地址*/
    if (dnp->dnp_broadcast_frame_flag&0x02)     
    {
        dnp->dnp_broadcast_frame_flag &= (~0x02);
        dnp->rec_broadcast_flag = 1; 
    }
    /*检查应用层请求确认标志*/
	if(dnp->dnp_broadcast_frame_flag&0x10)
	{
		dnp->dnp_request_apconfirm_flag = 1;
	}

	if ((dnp->rec_broadcast_flag == 1) || (dnp->dnp_broadcast_frame_flag&0x10))
	{
		if ((dnp->dnp_broadcast_frame_flag&0x10) == 0)
			dnp->rec_broadcast_flag = 0;    //清除收到广播报文标志
		dnp->dnp_send_data.send_data.iin_l |= IIN_L_ALLRTU; //设置广播消息标志
	}
	else
	{
		dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_ALLRTU); //置位广播消息标志
	}
    
    if (dnp->dnp_device_restart_flag == 1)
    {
        dnp->dnp_send_data.send_data.iin_l |= IIN_L_RESTART; //设置设备重启标志
    }

    if (dnp->dnp_request_timesyn_flag == 1)
    {
        dnp->dnp_send_data.send_data.iin_l |= IIN_L_SETTIME; //设置对时标志
    }
    
    dnp->dnp_send_data.send_data.ac = 0;
    
    //判断应用层功能码是否为响应请求
    if (APP_RESPONSE_CODE == fv_app_code)   /*请求响应功能码*/
    {        
        //判断应用层数据长度是都溢出
        if(dnp->ap_len>MAX_DNP_APP_LAYER_NO_CRC_LEN)
        {
            DNP_DEBUG("dnp->ap_len = %d", dnp->ap_len);
            dnp->dnp_request_apconfirm_flag = 1;
        }
        //判读是否是应用层第一帧报文
        if (0 == dnp->dnp_first_app_frame_flag)
        {
            dnp->dnp_send_data.send_data.ac |= A_FIR;   //设置第一帧标志
            if(DNP_NO_DO_NEED_PROCESS_FLAG == dnpCurrProcessDoOutStack(dnp))    //判断是否还需要处理
            {
                DNP_DEBUG("process finish");
                dnp->dnp_send_data.send_data.ac |= A_FIN;   //设置最后一帧标志
            }
            else
            {
                DNP_DEBUG("lv_do_search_index = %d\n",dnp->dnp_cur_process_do_index);
                dnp->dnp_first_app_frame_flag = 1;
                dnp->dnp_request_apconfirm_flag = 1;
                dnp->dnp_send_data.send_data.ac &= (~A_FIN);    //复位最后一帧报文标志
            }
        }
        else    //不是第一帧报文
        {
            if(DNP_NO_DO_NEED_PROCESS_FLAG == dnpCurrProcessDoOutStack(dnp))
            {
                DNP_DEBUG("process finish");
                dnp->dnp_send_data.send_data.ac |= A_FIN;       //设置最后一帧报文标志
                dnp->dnp_send_data.send_data.ac &= (~A_FIR);    //复位第一帧报文标志
                dnp->dnp_first_app_frame_flag = 0;
            }
            else
            {
                DNP_DEBUG("no process finish");
                dnp->dnp_send_data.send_data.ac &= (~A_FIR);    //复位第一帧报文标志    
                dnp->dnp_send_data.send_data.ac &= (~A_FIN);    //复位最后一帧报文标志
                dnp->dnp_request_apconfirm_flag = 1;
            }
        }
		
        DNP_DEBUG("dnp_request_apconfirm_flag = %d", dnp->dnp_request_apconfirm_flag);
        //判断是否需要应用层确认
        if (dnp->dnp_request_apconfirm_flag == 1)
        {
            dnp->dnp_send_data.send_data.ac |= A_CON;   //设置应用层确认标志
            dnp->sol_overtime_cnt = dnp->al_timeout*1000/TIMER_MS + 1;
            DNP_DEBUG("change state to APP_STATE_SOL_CON\n");
            dnp->cur_state = APP_STATE_SOL_CON; //设置请求确认状态
            dnp->dnp_request_apconfirm_flag = 0;
        }
        
        //判断链路层是否需要重发
        if(dnp->dl_retry)
        {
            dnp->dl_overtime_cnt = dnp->dl_timeout*1000/TIMER_MS + 1;
            dnp->dl_retry_cnt = 0;
        }
 
        dnp->dnp_seq_sol_last = dnp->cur_seq;
        dnp->dnp_send_data.send_data.ac |= (dnp->dnp_seq_sol_last&0x0f);    //设置应用层序号
        dnp->dnp_seq_sol_last++;
        dnp->dnp_seq_sol_last &= A_SEQ1;
        
        //判断是否有class1
        if(dnp->class1_num > dnp->class_in_buf[0])
        {
            DNP_DEBUG("has class1 ");
            dnp->dnp_send_data.send_data.iin_l |= IIN_L_CLASS1;
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_CLASS1);
        }
        //判断是否有class2
        if(dnp->class2_num > dnp->class_in_buf[1])
        {
            DNP_DEBUG("has class2 ");
            dnp->dnp_send_data.send_data.iin_l |= IIN_L_CLASS2;
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_CLASS2);
        }
        //判断是否有class3
        if(dnp->class3_num > dnp->class_in_buf[2])
        {
            DNP_DEBUG("has class3 ");
            dnp->dnp_send_data.send_data.iin_l |= IIN_L_CLASS3;
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_l &= (~IIN_L_CLASS3);
        }
        //判断收发发生缓冲区溢出
        if(dnp->buffer_overflow)
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_OVERFLOW;
        }
        else
        {
            dnp->dnp_send_data.send_data.iin_h &= (~IIN_H_OVERFLOW);
        }
            
        if (0 == dnp->ap_len)
        {
            dnp->ap_len = 4;
            dnp->saved_ap_len = dnp->ap_len;
        }
    }
    else if (APP_CONFIRM_CODE == fv_app_code)   //应用层确认报文
    {
        dnp->dnp_send_data.send_data.ac = 0xC0;
        dnp->dnp_send_data.send_data.ac |= APP_SEQ(dnp->dnp_rcv_data.rcv_data.struct_data.ac);  //发送序列号设置为接收序列号
        dnp->ap_len = 2;
        dnp->saved_ap_len = dnp->ap_len;
    }
    else if (APP_UNSOLICITED_CODE == fv_app_code)   //应用层主动上送没有请求的消息
    {
        dnp->dnp_send_data.send_data.ac |= SEQ_AC_OF_SOE;       //设置应用层控制字非请响应标志
        if(dnp->dnp_seq_unsol_last!=0xff)
            dnp->dnp_send_data.send_data.ac |= dnp->dnp_seq_unsol_last;
        else
            dnp->dnp_seq_unsol_last = 0;
        
        dnp->dnp_send_data.send_data.ac |= A_FIR;
        dnp->dnp_send_data.send_data.ac |= A_FIN;
        dnp->dnp_send_data.send_data.ac |= A_CON;
    }
    else
    {
        DNP_DEBUG("Application Layer 0x%02X", fv_app_code);
        return -1;
    }

    dnp->dnp_send_data.send_data.fc = fv_app_code;

    DNP_DEBUG("AL AC[0x%02x]", dnp->dnp_send_data.send_data.ac);

    return NORMAL_SUCCESS;

}

//--------------------------------------------------------------------
//   Function: sendDataMakePacket
//      Input: const unsigned char *fv_p_send_data:
//             struct UART *dp:
//     Output: unsigned char *dnp_send_data:
//     Return: int
//Description: 设置传输层控制字和组装传输层和应用层报文
// ModifyTime       Reason
//--------------------------------------------------------------------
int sendDataMakePacket(DNP *dnp, unsigned char *fv_p_send_data, unsigned char *dnp_send_data)
{
    Uint16 i;
    //参数检查
    if ((dnp==NULL) || (fv_p_send_data==NULL) || (dnp->active==0))
    {
        DNP_DEBUG("invalid data, connetion may be interrupted!");
        if (dnp)
        {
            dnp->ap_cur_len = 0;
            dnp->ap_len = 0;
        }
        return -1;
    }

    dnp_send_data[0] = 0;
    dnp->saved_ap_cur_len = dnp->ap_cur_len;

    DNP_DEBUG("ap_cur_len[%u] app_len[%u]", dnp->ap_cur_len, dnp->ap_len);
    
    if(dnp->ap_cur_len==0)
    {
        dnp_send_data[0] |= T_FIR;  //如果应用层当前长度为0，标记传输层第一帧报文
    }
    //数据可以一帧发送完成，标记传输层最后一针报文
    if((dnp->ap_len-dnp->ap_cur_len)<=MAX_DNP_APP_LAYER_NO_CRC_LEN) /*传输层+应用层最大是250个字节*/
    {
        dnp_send_data[0] |= T_FIN;
        dnp->snd_len = dnp->ap_len - dnp->ap_cur_len;
    }
    else
    {
        DNP_DEBUG("Application Layer Fragmentation");
        dnp->snd_len = MAX_DNP_APP_LAYER_NO_CRC_LEN;
    }
    
    if((dnp_send_data[0]&0xc0)!=0xc0)
    {
        usleep(pDnp30->multi_delay_time*100);
    }
    
    //复制应用层数据
    for(i=0;i<dnp->snd_len;i++)               
        dnp_send_data[i+1] = fv_p_send_data[dnp->ap_cur_len++];

    dnp_send_data[0] |= dnp->dnp_th_seq_last;   //设置传输层序号
    dnp->dnp_th_seq_last++;
    dnp->dnp_th_seq_last &= T_SEQ;

    dnp->snd_len = dnp->snd_len + 1;    //这里+1应该是传输层控制字一个字节
    if(dnp->ap_cur_len>=dnp->ap_len)
    {
        dnp->ap_cur_len = 0;
        dnp->ap_len = 0;
    }    

// #if ENABLE_DEBUG
//     for ( i = 0; i < dnp->snd_len; i++)
//     {
//         /* code */
//         DNP_DEBUG("0x%02x ", dnp_send_data[i]);
//     }
//     DNP_DEBUG("\n");

// #endif
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: sendDnpData
//      Input: const unsigned char *fv_p_send_data
//             struct UART *dp:
//             Uint8 fv_app_code
//     Output: void
//     Return: int
//Description: 构造完整的DNP报文
// ModifyTime       Reason
//--------------------------------------------------------------------
int sendDnpData(DNP *dnp, unsigned char const *fv_p_send_data, Uint8 fv_app_code)
{
    Uint16 lv_crc;
    Uint16 i;
    Uint16 lv_send_data_length = 0;
    Uint16 lv_data_length;
    static char send_buf[512] = {0};


    // DNP_DEBUG("0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", fv_p_send_data[0],
    //                                                 fv_p_send_data[1],
    //                                                 fv_p_send_data[2],
    //                                                 fv_p_send_data[3],
    //                                                 fv_p_send_data[4]);

    // DNP_DEBUG("cur state [%u]", dnp->cur_state);
    //参数检查
    if ((dnp==NULL) || (fv_p_send_data==NULL) || (dnp->active==0))
    {
        DNP_DEBUG("invalid data, connetion may be interrupted!");
        return -1;
    }

    //检查广播标志
    if (dnp->dnp_broadcast_frame_flag&0x01)
	{
        dnp->dnp_broadcast_frame_flag |= 0x02;
        dnp->dnp_broadcast_frame_flag &= (~0x01);
        return NORMAL_SUCCESS;
    }
    
    //填充起始字节
    send_buf[lv_send_data_length++] = DNP_SYSNC1;
    send_buf[lv_send_data_length++] = DNP_SYSNC2;
	
    //填充报文长度字段和链路层控制域功能码
    send_buf[lv_send_data_length++] = dnp->snd_len + 5; //长度5是链路层数据长度【链路层控制码+源地址+目的地址】
    send_buf[lv_send_data_length++] = dnp->link_control;
	
    //判断应用程功能码是否为自发响应，设置主站链路层地址
    if(fv_app_code==APP_UNSOLICITED_CODE)
    {    
        send_buf[lv_send_data_length++] = LSB(dnp->master_addr);
        send_buf[lv_send_data_length++] = MSB(dnp->master_addr);
    }
    else
    {
        send_buf[lv_send_data_length++] = dnp->dnp_rcv_data.rcv_data.struct_data.src_addr_l;
        send_buf[lv_send_data_length++] = dnp->dnp_rcv_data.rcv_data.struct_data.src_addr_h;
    }  
      
    //设备从站链路层地址
    send_buf[lv_send_data_length++] = LSB(dnp->dnp_addr);
    send_buf[lv_send_data_length++] = MSB(dnp->dnp_addr);

    lv_crc = crcCal((unsigned char *)send_buf, 8);
    send_buf[lv_send_data_length++] = lv_crc&0xFF;
    send_buf[lv_send_data_length++] = (lv_crc>>8)&0xFF;

    lv_data_length = dnp->snd_len;

    //数据长度大于16个字节时候，组成一个数据块
    while (lv_data_length > (Uint16)15)
    {
        lv_crc = crcCal(fv_p_send_data, 16);
        for(i = 0; i < (Uint16)16; i++)
        {
            send_buf[lv_send_data_length++] = fv_p_send_data[i];
        }
        send_buf[lv_send_data_length++] = lv_crc&0xFF;
        send_buf[lv_send_data_length++] = (lv_crc>>8)&0xFF;
        lv_data_length -= 16;
        fv_p_send_data += 16;
    }

    //不足16个字节，但是数据长度不为0
    if (0 != lv_data_length)
    {
        lv_crc = crcCal(fv_p_send_data, lv_data_length);
        for(i = 0; i < lv_data_length ; i++)
        {
            send_buf[lv_send_data_length++] = fv_p_send_data[i];
        }
        send_buf[lv_send_data_length++] = lv_crc&0xFF;
        send_buf[lv_send_data_length++] = (lv_crc>>8)&0xFF;
    }
    //发送数据
    if (dnp->port >= MAXCONSOLE)
    {
        write(uart[dnp->port-MAXCONSOLE].wr_fd,send_buf,lv_send_data_length);
        uart[dnp->port-MAXCONSOLE].send_frame_num++;
    }
    else
    {
        dnpAddL1ListBufWithCheck(dnp,send_buf,lv_send_data_length);
    }
    //复位内部状态字
    dnp->dnp_send_data.send_data.iin_l = 0; 
    dnp->dnp_send_data.send_data.iin_h = 0; 

    if(dnp->print_rpt==0x55aa)
    {
        DNP_DEBUG("\nDNP PORT %d Send Frame:\r\n",dnp->port);
        for (i = 0; i < lv_send_data_length; i++)
        {
           DNP_DEBUG("%02x ", send_buf[i]);
        }
        DNP_DEBUG("\r\n");
	}	
    memcpy(dnp->dnp_send_data_bk, send_buf, lv_send_data_length);   //备份发送消息
    dnp->dnp_send_data_len_bk = lv_send_data_length;                //备份发送长度
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: sendMinLengthDnpFrame
//      Input: unsigned char fv_link_control:���ܿ�����
//             DNP *dnp
//     Output: void
//     Return: int
//Description: ���͹̶���С���ȵı���
// ModifyTime       Reason
//--------------------------------------------------------------------

int sendMinLengthDnpFrame(DNP *dnp, unsigned char fv_link_control)
{
    if ((dnp==NULL) || (dnp->active==0))
    {
        DNP_DEBUG("invalid data, connetion may be interrupted!");
        return -1;
    }
    
    dnp->link_control = fv_link_control;
    dnp->snd_len = 0;   //应用层和传输层数据长度为0
    sendDnpData(dnp, dnp->dnp_send_data.data,APP_RESPONSE_CODE);
    return NORMAL_SUCCESS;
}

/**
 * @brief 设置di,ai class
 */
int initMapRelatedVar(DNP *dnp)
{
    int i;

    if(dnp->p_bi_class)
    {
        free(dnp->p_bi_class);
        dnp->p_bi_class = NULL;
    }
    dnp->p_bi_class = malloc(dnp_map[dnp->map_index].bi_item.num*sizeof(Uint8));
    if(dnp->p_bi_class==NULL)
    {
        DNP_DEBUG("Calloc p_bi_class failed\n");
        return NORMAL_ERROR;
    }     
    //遍历DI
    for(i=0;i<dnp_map[dnp->map_index].bi_item.num;i++)
    {    
        //如果class没有设置，则使用默认class
        if (pDnp30->class_use_map_not_set == 0)
            dnp->p_bi_class[i] = dnp->def_class_bi;
        else
            dnp->p_bi_class[i] = dnp_map[dnp->map_index].bi_item.item[i].class;
    }   
    if(dnp->p_ai_map_rel)
    {
        free(dnp->p_ai_map_rel);
        // dnp->p_ai_map_rel = NULL;
    }
    dnp->p_ai_map_rel = malloc(dnp_map[dnp->map_index].ai_item.num*sizeof(AI_MAP_RELATED));
    if(dnp->p_ai_map_rel==NULL)
    {
        DNP_DEBUG("Calloc space for p_ai_map_rel failed\n");
        return NORMAL_ERROR;
    }   
    //遍历ai    
    for(i=0;i<dnp_map[dnp->map_index].ai_item.num;i++)
    {
        //如果class没有设置，则使用默认class
        if (pDnp30->class_use_map_not_set == 0)
            dnp->p_ai_map_rel[i].class = dnp->def_class_ai;
        else
            dnp->p_ai_map_rel[i].class = dnp_map[dnp->map_index].ai_item.item[i].class;
        
        dnp->p_ai_map_rel[i].deadband = dnp_map[dnp->map_index].ai_item.item[i].deadband;
        dnp->p_ai_map_rel[i].old_value = 0.0;
        dnp->p_ai_map_rel[i].in_buffer = 0;
    } 
    dnp->map_old = dnp->map_index;
    return NORMAL_SUCCESS;
}

int sys_my_max(int *data, int num)
{
	int i,temp;
    temp = data[0];
    for(i=0;i<num;i++) 
    {
    	if(temp<data[i]) 
    	{
    		temp = data[i];
    	}
    }
    return temp;
}

// dnpʹ�ܻ��ߵ���仯���жϵ���Ƿ���Ч
int verifyMap(DNP *dnp)
{
    dnp->cfg_error = 0;
    
    if(dnp->port<MAXCONSOLE)  // ����
    {
        if((dnp_map[dnp->map_index].exist==0)&&(dnp->session_en))
        {
            dnp->cfg_error = 1;
        }
    }
    else // ����
    {
        if((dnp_map[dnp->map_index].exist==0)&&(uart[dnp->port-MAXCONSOLE].protocol==RS485_DNP30))            
            dnp->cfg_error = 1;
    }

    writeOutVarVal(&dnp->cfg_error);
    return NORMAL_SUCCESS;
}


int getAiAoValue(DNP *dnp, ITEM_INFO *p_item_info, float *p_analog_value)
{
    double local_double_value;
    IN_VALUE *p_in_value;
    Uint16 lv_item_index;
    DESCRIPTION *p_signal_desc;
    SETTING *p_setting;
    VALUE *value_ptr;
    
    if(p_item_info->valid==0)       //判断数据点是否有效
    {
       // DNP_DEBUG("item is invalid \n");
        return NORMAL_ERROR;
    }

    lv_item_index = p_item_info->item_index;
    p_signal_desc = p_item_info->p_signal_desc;
    if(p_signal_desc==NULL) 
    {
        DNP_DEBUG("p_signal_desc of item is NULL \n");
        return NORMAL_ERROR;
    }

    // DNP_DEBUG("lv_item_index = %d ", lv_item_index);

    /* 判断数据点类型是否为模拟量并且索引是否越限 */
    if((p_item_info->type==GRP_TYPE_TELEMETER)&&(lv_item_index>=pDnp30->telemeter_refer_table->num))
    {
        DNP_DEBUG("lv_item_index >= telemeter_refer_table num");
        return NORMAL_ERROR;
    }
    
    if((p_item_info->type==GRP_TYPE_MEASURE)||(p_item_info->type==GRP_TYPE_TELEMETER)||(p_item_info->type==GRP_TYPE_FAULTINFO) || (p_item_info->type==GRP_TYPE_FORWARD))
    {
        if(p_item_info->p_signal_value==NULL)
        {
            DNP_DEBUG("p_signal_value is NULL");
            return NORMAL_ERROR;
        }
        p_in_value = getInVarVal(p_item_info->p_signal_value);
        if(p_in_value==NULL)
        {
            DNP_DEBUG("p_in_value is NULL \n");
            return NORMAL_ERROR;
        }
        //DNP_DEBUG("F: %s L: %d p_In_val[%f] \n", __FILE__, __LINE__, p_in_value->f_value);
        
        if( *(pDnp30->p_comm_test_enable) &&(p_item_info->type==GRP_TYPE_TELEMETER) && pDnp30->p_test_telemeter_valid[lv_item_index] )
        {
            if(strchr(p_signal_desc->format,'f'))
            {
                *p_analog_value = pDnp30->p_test_telemeter_value[lv_item_index];
            }
            else
            {
                *p_analog_value = rintf(pDnp30->p_test_telemeter_value[lv_item_index]);
            }        
        }
        else
        {
            *p_analog_value = dnpAnaValToIntWithPoint(p_in_value, p_signal_desc);
        }
    }
    else if( (p_item_info->type==GRP_TYPE_ENABLE_VBI)
      || (p_item_info->type==GRP_TYPE_PARAMETER)
      || (p_item_info->type==GRP_TYPE_SETTING) )
    {
        p_setting = &(p_item_info->setting_info);
        if(pDnp30->sys_to_app.p_settinggrps->group[p_setting->grp].section_num > 1)
            value_ptr = getDeviceSettingValue(p_setting->grp,pDnp30->sys_to_app.p_settinggrps->current_section,p_setting->inf);
        else
            value_ptr = getDeviceSettingValue(p_setting->grp,1,p_setting->inf);
        if(value_ptr==NULL)
        {
            dnp->dnp_send_data.send_data.iin_h |= IIN_H_UNKNOWN_Q;
            DNP_DEBUG("value_ptr is NULL\n");
            return DNP_CURR_DO_PROCESS_FINISH;
        }    
        local_double_value = value_ptr->value.f_value;
        *p_analog_value = dnpSetValToIntWithPoint(&local_double_value, p_signal_desc);
    }
    else if(p_item_info->type==GRP_TYPE_TELEREGULATE)
    {
        if(p_item_info->p_signal_value==NULL)
        {
            DNP_DEBUG("p_signal_value is NULL");
            return NORMAL_ERROR;
        }
        p_in_value = getInVarVal(p_item_info->p_signal_value);
        DNP_DEBUG("F: %s L: %d p_In_val[%f] \n", __FILE__, __LINE__, p_in_value->f_value);

        if(p_in_value==NULL)
        {
            DNP_DEBUG("p_in_value is NULL");
            return NORMAL_ERROR;
        }
        *p_analog_value = dnpAnaValToIntWithPoint(p_in_value, p_signal_desc);
    }
    return NORMAL_SUCCESS;
}

// ɾ�������е����е�
int dnpDelEventBuf(DNP *dnp)
{
    int i;
    
    delListBuflAll(dnp->event_list_buf);
    delListBuflAll(dnp->sol_present_list_buf);
    dnp->ai_chg_num = 0;
    dnp->bi_chg_num = 0;
    dnp->class1_num = 0;
    dnp->class2_num = 0;
    dnp->class3_num = 0;
    
    for (i=0; i<3;i ++)
    {
        dnp->class_in_buf[i] = 0;       
    }
    
    dnp->buf_num = dnp->event_list_buf->buf_num;
    return NORMAL_SUCCESS;
}

// ��ӡ�������class����Ϣ
int printAppCommInfo(DNP *dnp)
{
    int i;
    DNP_ITEM *p_item;
    DNP_MAP *p_map;
    p_map = &(dnp_map[dnp->map_index]);
    if(p_map->exist==0)
    {
        DNP_DEBUG("MAP file %s doesnot exist\n",p_map->file_name);
        return -1;
    }
    p_item = &(p_map->bi_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,valid=%d,class=%d\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type),p_item->item[i].valid,dnp->p_bi_class[i]);
        }
    }
    p_item = &(p_map->bo_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,valid=%d,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type),p_item->item[i].valid
                                                             ,p_item->item[i].factor,dnp->p_ai_map_rel[i].deadband);
        }
    }
    p_item = &(p_map->ai_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,valid=%d,class=%d,factor=%d,deadband=%f,p_signal_value=%ld\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type),p_item->item[i].valid,dnp->p_ai_map_rel[i].class
                                                             ,p_item->item[i].factor,dnp->p_ai_map_rel[i].deadband,(Uint32)p_item->item[i].p_signal_value);
        }
    }
    p_item = &(p_map->ao_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,valid=%d,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type),p_item->item[i].valid
                                                             ,p_item->item[i].factor,dnp->p_ai_map_rel[i].deadband);
        }
    }
    return NORMAL_SUCCESS;
}

//--------------------------------------------------------------------
//   Function: externCmdCB
//      Input: void* arg
//     Output: void*
//     Return: 
//Description: ���̳߳���ִ����չ����
// ModifyTime: 
//--------------------------------------------------------------------
void *externCmdCB(void* arg)
{
    DNP_TELE_CHECK_STR *p_tele_check = (DNP_TELE_CHECK_STR *)arg;
    Uint8 lv_index = p_tele_check->extern_index;

    pDnp30->extern_cmd[lv_index] = 1;
    writeOutVarVal(&pDnp30->extern_cmd[lv_index]);
    
    if(p_tele_check->on_time[0])
        usleep(p_tele_check->on_time[0]*1000);
    else
        usleep(500*1000);
    
    pDnp30->extern_cmd[lv_index] = 0;
    writeOutVarVal(&pDnp30->extern_cmd[lv_index]);
    return NULL;
}

int clearSolBuf(DNP *dnp)
{
    size_t i;
    resetPresendNode(dnp);
    dnp->cur_state = APP_STATE_IDLE;
    dnp->ap_cur_len = 0;
    dnp->ap_len = 0;
    dnp->dnp_first_app_frame_flag = 0;
    for (i = 0; i < MAX_DNP_REQ_DO; i++)
    {
         dnp->dnp_req_do_stack[i].request_flag = 0;
         dnp->dnp_req_do_stack[i].end_flag = 0;
         dnp->dnp_cur_process_do_index = DNP_NO_DO_NEED_PROCESS;
    }
    return NORMAL_SUCCESS;
}

int sendResetLinkRpt(DNP *dnp)
{    
    sendMinLengthDnpFrame(dnp, FUNC_RESET_DL + B_PRM); // ȷ��
    dnp->send_fcb_flag = 1;
    dnp->dl_overtime_cnt = dnp->dl_timeout*1000/TIMER_MS + 1;
    return NORMAL_SUCCESS;
}


