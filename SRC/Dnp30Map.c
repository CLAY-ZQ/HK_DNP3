#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "listbuf.h"
#include "Dnp30.h"
#include "AppDnp.h"
#include "uart.h"

#include "Dnp30Map.h"

//1+4  默认点表加4个自定义点表  
DNP_MAP  dnp_map[DNP_MAP_NUM+1];

const char *device_id_str              = "name";
const char *subq_id_str                = "subqNo";

const char *grp_num_str                = "grp_num=\"";
const char *item_num_str               = "item_num=\"";
const char *saddr_str                  = "sAddr=\"";
const char *desc_str                   = "desc=\"";
const char *type_str                   = "type=\"";
const char *factor_str                 = "coefficient=\"";
const char *deadband_str               = "deadband=\"";
const char *class_str                  = "class=\"";
const char *pointno_str                = "point=\"";
const char *dstpid_str                 = "pid=\"";
//add by clay
const char *unso_str                   = "unso=\"";         //非请响应属性

const char *di_start_str               = "<Item";
const char *di_end_str                 = "/>";
const char *double_quotation_str       = "\"";
// const char *idx_str                    = "index=\"";


const char *bi_str                    = "Binary Input";
const char *bo_str                    = "Binary Output";
const char *ai_str                    = "Analog Input";
const char *ao_str                    = "Analog Output";
const char *po_str                    = "Pluse Output";

// 根据keystr，获取其中的值
char *getXmlItem(const char *p_in_buf, const char *key_str)
{
    static char line_buf[1024];
    char *pos1,*pos2;
    strncpy(line_buf,p_in_buf,1024);
    
    pos1=strstr(line_buf,key_str);
	if(pos1 == NULL) return NULL;
	pos1 += strlen(key_str);
	
	pos2=strstr(pos1,double_quotation_str);
	if(pos2 == NULL) return NULL;
	*pos2='\0';
    return pos1;
}


int parseXmlNode(FILE *fp, char *line_buf, DNP_ITEM *p_item, Uint32 *line_num)
{
    char *xml_item,*p_pos1;
    int i;
    char str[100];
    int item_num;
    
    sprintf(str,"%s=\"%s\"",device_id_str,p_item->key_str);
    if(strstr(line_buf,str))
    {
        xml_item = getXmlItem(line_buf,item_num_str);
        item_num = atoi(xml_item);

        DNP_DEBUG("item num = %d ", item_num);

        if((item_num>65535)||(item_num<0))
        {            
            DNP_DEBUG("num(%d) of a group is ilegel\n",item_num);   
            return -1;
        }
        if(item_num==0)
            return 0;
        //DNP_DEBUG("get title, num = %d\n",item_num);        
        p_item->item = calloc(1,item_num * sizeof(ITEM_INFO));
        p_item->num = item_num;
        for(i=0;i<item_num;i++)
        {
            (*line_num)++;
            if (fgets(line_buf,1024,fp)==NULL)
            {
                DNP_DEBUG("myfgets is null, line_num = %ld\n",*line_num);
                return -1;
            }
            if(strstr(line_buf,di_start_str))
            {
                p_item->item[i].valid = 1;
                xml_item = getXmlItem(line_buf,saddr_str);
                if(xml_item == NULL)
                {
                    DNP_DEBUG("xml_item is null \n");
                    p_item->item[i].valid = 0;
                    continue;
                }
                memcpy(p_item->item[i].sAddr,xml_item,strlen(xml_item));
                xml_item = getXmlItem(line_buf,type_str);
                p_pos1 = strchr(xml_item,':');
                if(p_pos1)
                {                
                    p_item->item[i].type = atoi(p_pos1+1);
                }
                else
                {
                    DNP_DEBUG("parse format of type error in line %ld\n",*line_num);
                    return -1;
                }
                xml_item = getXmlItem(line_buf,deadband_str);
                if(xml_item)
                {
                    p_item->item[i].deadband = atof(xml_item);
                }
                else
                {
                    p_item->item[i].deadband = 0;
                }
                xml_item = getXmlItem(line_buf,factor_str);
                if(xml_item)
                {
                    p_item->item[i].factor = atoi(xml_item);
                    if(p_item->item[i].factor==0)
                        p_item->item[i].factor = 1;
                }
                else
                {
                    p_item->item[i].factor = 1;
                }
                //获取非请响应属性，如果没有则不支持突发
                xml_item = getXmlItem(line_buf,unso_str);
                if(xml_item)
                {
                    p_item->item[i].unso = atoi(xml_item);
                }
                else
                {
                    p_item->item[i].unso = 0;
                } 
                //获取PID
                xml_item = getXmlItem(line_buf, dstpid_str);
                if (xml_item)
                {
                    /* code */
                    p_item->item[i].dstpid = atoi(xml_item);
                }
                else
                {
                    p_item->item[i].dstpid = 8;
                }

                //获取信号的class
                xml_item = getXmlItem(line_buf,class_str);
                if(xml_item)
                {
                    p_item->item[i].class = atoi(xml_item);
                }
                else
                {
                    p_item->item[i].class = 0;
                }  
                
                //读取点号
                xml_item = getXmlItem(line_buf,pointno_str);
                if(xml_item)
                {
                    p_item->item[i].point = atoi(xml_item);
                }
                else
                {
                    p_item->item[i].point = 0;
                }
            }
            else
            {
                DNP_DEBUG("unknown line %s, line_num = %ld\n",line_buf,*line_num);
                return -1;
            }
        }
        (*line_num)++;
        if (fgets(line_buf,1024,fp)==NULL)
        {
            DNP_DEBUG("myfgets is null, line_num = %ld\n",*line_num);
            fclose(fp);
            return -1;
        }
        if(strstr(line_buf, "</DataSet>")==NULL)
        {
            DNP_DEBUG("unknown line %s, line_num = %ld\n",line_buf,*line_num);
            return -1;
        }
    }

    return 0;
}

int parseDnpMap(DNP_MAP *p_map)
{
    FILE   *fp;
    static char line_buf[1024];
    Uint32 line_num=0;
    int ret;
    fp = fopen(p_map->file_name,"r");
    if (fp == NULL)
    {
        DNP_DEBUG("fopen %s error\n",p_map->file_name);
        return -1;
    }  
    p_map->exist = 1;
    strncpy(p_map->bi_item.key_str,bi_str,NAME_STRING_LEN);     //开关量输入
    p_map->bi_item.num = 0;
    strncpy(p_map->bo_item.key_str,bo_str,NAME_STRING_LEN);     //开关量输出
    p_map->bo_item.num = 0;
    strncpy(p_map->ai_item.key_str,ai_str,NAME_STRING_LEN);     //模拟量输入
    p_map->ai_item.num = 0;
    strncpy(p_map->ao_item.key_str,ao_str,NAME_STRING_LEN);     //模拟量输出
    p_map->ao_item.num = 0;
    strncpy(p_map->po_item.key_str,po_str,NAME_STRING_LEN);     //脉冲输出
    p_map->po_item.num = 0;

    while(!feof(fp))    // 未到文件尾
    {
        line_num++;
        if (fgets(line_buf,1024,fp)==NULL)
        {
            DNP_DEBUG("end of the file, line_num = %ld\n",line_num);
            break;
        }

        DNP_DEBUG("line buf = %s ", line_buf);

        ret = parseXmlNode(fp, line_buf, &(p_map->bi_item), &line_num);
        if(ret == -1)
        {
            DNP_DEBUG("parseXmlNode bi error\n");
            fclose(fp);
            return -1;            
        }
        ret = parseXmlNode(fp, line_buf, &(p_map->bo_item), &line_num);
        if(ret == -1)
        {
            DNP_DEBUG("parseXmlNode bo error\n");
            fclose(fp);
            return -1;            
        }
        ret = parseXmlNode(fp, line_buf, &(p_map->ai_item), &line_num);
        if(ret == -1)
        {
            DNP_DEBUG("parseXmlNode ai error\n");
            fclose(fp);
            return -1;            
        }
        ret = parseXmlNode(fp, line_buf, &(p_map->ao_item), &line_num);
        if(ret == -1)
        {
            DNP_DEBUG("parseXmlNode ao error\n");
            fclose(fp);
            return -1;            
        }
        ret = parseXmlNode(fp, line_buf, &(p_map->po_item), &line_num);
        if(ret == -1)
        {
            DNP_DEBUG("parseXmlNode ao error\n");
            fclose(fp);
            return -1;            
        }
    } 
    fclose(fp);
    return 0;
}

void printXmlMap(DNP_MAP *p_map)
{
    int i;
    DNP_ITEM *p_item;
    if(p_map->exist==0)
    {
        DNP_DEBUG("MAP file %s doesnot exist\n",p_map->file_name);
        return;
    }
    p_item = &(p_map->bi_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type)
                                                             ,p_item->item[i].factor,p_item->item[i].deadband);
        }
    }
    p_item = &(p_map->bo_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type)
                                                             ,p_item->item[i].factor,p_item->item[i].deadband);
        }
    }
    p_item = &(p_map->ai_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type)
                                                             ,p_item->item[i].factor,p_item->item[i].deadband);
        }
    }
    p_item = &(p_map->ao_item);
    if(p_item)
    {
        DNP_DEBUG("key=%s,num=%d\n",p_item->key_str,p_item->num);
        for(i=0;i<p_item->num;i++)
        {
            DNP_DEBUG("saddr=%s,type=%s,factor=%d,deadband=%f\n",p_item->item[i].sAddr,getTypeStr(p_item->item[i].type)
                                                             ,p_item->item[i].factor,p_item->item[i].deadband);
        }
    }
}

//依次注册各个信号
int registerDnpMap(DNP30 *dp, int index)
{
    int i,j,k;
    DNP_MAP *p_map;
    DNP_ITEM *p_item;
    ITEM_INFO *p_item_info;
    SETTING *p_setting;    

    p_map = &(dnp_map[index]);
    if(p_map->exist == 0)
    {
        return NORMAL_ERROR;
    }
    p_item = &(p_map->bi_item);     //指向数字量输入
    DNP_DEBUG("DI number [%u]", p_item->num);
    for(j=0;j<p_item->num;j++)  //遍历开关量点表
    {
        p_item_info = &(p_item->item[j]);
        if (p_item_info->valid == 0)   //判断数据点是否有效
        {           
            DNP_DEBUG("p_item_info of bi item %d is unvalid!\n",j);
            continue;
        }
        //获取信号的描述
        p_item_info->p_signal_desc = getSignalDesc(p_item_info->sAddr);
        if(p_item_info->p_signal_desc==NULL)
        {
            DNP_DEBUG("get signal_desc of %s failed!\n",p_item_info->sAddr);
            p_item_info->valid = 0;
            continue;
        }

        //判断显示属性
        // if( (p_item_info->p_signal_desc->show_attr&(1<<FORMAT_CTRL_IEC103)) )
        // {
        //     p_item_info->valid = 1;
        // }
        // else
        // {
        //     p_item_info->valid = 0;
        //     continue;
        // }

        switch(p_item_info->type)
        {
            case GRP_TYPE_TRIP:     //动作元件
                // DNP_DEBUG("reg trip (%s)\n", p_item_info->sAddr);
                for(k=0;k<dp->trip_refer_table->num;k++)    //遍历动作引用表，找到对应的动作
                {
                    if(p_map->p_trip_item_index[k]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->trip_description[k]))
                    {                    
                        p_map->p_trip_item_index[k] = j;                    
                        p_item_info->p_signal_value = dp->p_trip_value[k];
                        break;
                    }                
                }
                if(k==dp->trip_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in trip refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;
            case GRP_TYPE_SELFSUPERV:   //装置自检
                for(k=0;k<dp->selfsuperv_refer_table->num;k++)
                {
                    if(p_map->p_selfsuperv_item_index[k]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->selfsuperv_description[k]))
                    {                    
                        p_map->p_selfsuperv_item_index[k] = j;                    
                        p_item_info->p_signal_value = dp->p_selfsuperv_value[k];
                        break;
                    }                
                }
                if(k==dp->selfsuperv_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in selfsuperv refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;
            case GRP_TYPE_BINARY:
            case GRP_TYPE_ENABLE_BI:
            case GRP_TYPE_FORWARD:
                for(k=0;k<dp->binchg_refer_table->num;k++)
                {
                    if(p_map->p_binchg_item_index[k]!=0xffff) continue;

                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->binchg_description[k]))
                    {                    
                        p_map->p_binchg_item_index[k] = j;          
                        p_item_info->p_signal_value = dp->p_binchg_value[k];
                        break;
                    }                
                }
                if(k==dp->binchg_refer_table->num)
                {
                    // DNP_DEBUG("cannot find %s in bingchg refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;
            default:
            break;
        }
    }

    p_item = &(dnp_map[index].bo_item); //指向数字量输出
    DNP_DEBUG("DO number [%u]", p_item->num);
    for(j=0;j<p_item->num;j++)
    {
        p_item_info = &(p_item->item[j]);
        if (p_item_info->type == GRP_TYPE_EXTEND)
        {          
            p_item_info->valid = 1;
            continue;
        }
        if (p_item_info->valid == 0)
        {           
            DNP_DEBUG("p_item_info of bo item %d is unvalid!\n",j);
            continue;
        }
        if(p_item_info->type != GRP_TYPE_FORWARD) 
        {
            p_item_info->p_signal_desc = getSignalDesc(p_item_info->sAddr);
            if(p_item_info->p_signal_desc==NULL)
            {
                DNP_DEBUG("get signal_desc of %s failed!\n",p_item_info->sAddr);
                p_item_info->valid = 0;
                continue;
            }
        }

        // if( (p_item_info->p_signal_desc->show_attr&(1<<FORMAT_CTRL_IEC103)) )
        // {
        //     p_item_info->valid = 1;
        // }
        // else
        // {
        //     DNP_DEBUG("show_attr of %s 0!\n",p_item_info->sAddr);
        //     p_item_info->valid = 0;
        //     continue;
        // }
        switch(p_item_info->type)
        {
            case GRP_TYPE_TELECTRL:
                for(i=0;i<dp->telectrl_refer_table->num;i++)
                {
                    if(p_map->p_telectrl_item_index[i]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->telectrl_description[i]))
                    {                    
                        p_map->p_telectrl_item_index[i] = j;
                        p_item_info->p_logic2comm = &(dp->p_telectrl_logic2comm[i]);
                        // p_item_info->item_index = i;
                        break;
                    }                
                }
                if(i==dp->telectrl_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;    
            // case GRP_TYPE_SETTING:
            // case GRP_TYPE_PARAMETER:
            case GRP_TYPE_ENABLE_VBI:
                p_setting = getSettingInfoByName(p_item_info->sAddr);            
                if(p_setting==NULL)
                {
                    DNP_DEBUG("getSettingInfoByName of setting %s error\n" ,p_item_info->sAddr);
                    p_item_info->valid = 0;
                    break;
                }
                p_item_info->setting_info.grp = p_setting->grp;
                p_item_info->setting_info.inf = p_setting->inf;
                p_item_info->setting_info.section = p_setting->section;
            break;    
            default:
            break;
        }
    }
    p_item = &(dnp_map[index].ai_item);     //指向模拟量输入
    DNP_DEBUG("AI number [%u]", p_item->num);
    for(j=0;j<p_item->num;j++)
    {
        p_item_info = &(p_item->item[j]);
        if (p_item_info->valid == 0)
        {           
            DNP_DEBUG("p_item_info of ai item %d is unvalid!\n",j);
            continue;
        }
        p_item_info->p_signal_desc = getSignalDesc(p_item_info->sAddr);
        if(p_item_info->p_signal_desc==NULL)
        {
            DNP_DEBUG("get signal_desc of %s failed!\n",p_item_info->sAddr);
            p_item_info->valid = 0;
            continue;
        }
    

        //显示属性
        // if( (p_item_info->p_signal_desc->show_attr&(1<<FORMAT_CTRL_IEC103)) )
        // {
        //     p_item_info->valid = 1;
        // }
        // else
        // {
        //     p_item_info->valid = 0;
        //     continue;
        // }
        switch(p_item_info->type)
        {
            case GRP_TYPE_TELEMETER:
            case GRP_TYPE_FORWARD:
                for(k=0;k<dp->telemeter_refer_table->num;k++)
                {
                    if(p_map->p_telemeter_item_index[k]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->telemeter_description[k]))
                    {                    
                        p_map->p_telemeter_item_index[k] = j;
                        if(dp->p_telemeter_value[k]==NULL)
                        {
                            DNP_DEBUG("p_signal_value of ai %d is NULL\n",j);
                            return NORMAL_ERROR;
                        }
                        else
                        {                                
                            p_item_info->p_signal_value = dp->p_telemeter_value[k];
                        }
                        p_item_info->item_index = k;
                        break;
                    }                
                }
                if(k==dp->telemeter_refer_table->num)
                {
                    // DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;
            case GRP_TYPE_MEASURE:
                for(k=0;k<dp->analog_refer_table->num;k++)
                {
                    if(p_map->p_analog_item_index[k]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->analog_description[k]))
                    {                    
                        p_map->p_analog_item_index[k] = j;
                        if(dp->p_analog_value[k]==NULL)
                        {
                            DNP_DEBUG("p_signal_value of ai %d is NULL\n",j);
                            return NORMAL_ERROR;
                        }
                        else
                        {                                
                            p_item_info->p_signal_value = dp->p_analog_value[k];
                        }
                        break;
                    }                
                }
                if(k==dp->analog_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
                break;
            case GRP_TYPE_FAULTINFO:
                for(k=0;k<dp->fault_info_refer_table->num;k++)
                {
                    if(p_map->p_fault_info_item_index[k]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->fault_info_description[k]))
                    {                    
                        p_map->p_fault_info_item_index[k] = j;
                        if(dp->p_fault_info_value[k]==NULL)
                        {
                            DNP_DEBUG("p_signal_value of ai %d is NULL\n",j);
                            return NORMAL_ERROR;
                        }
                        else
                        {                                
                            p_item_info->p_signal_value = dp->p_fault_info_value[k];
                        }
                        break;
                    }                
                }
                if(k==dp->fault_info_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
                break;
            case GRP_TYPE_SETTING:
            case GRP_TYPE_PARAMETER:
            case GRP_TYPE_ENABLE_VBI:
                p_setting = getSettingInfoByName(p_item_info->sAddr);            
                if(p_setting==NULL)
                {
                    DNP_DEBUG("getSettingInfoByName of setting %s error\n" ,p_item_info->sAddr);
                    p_item_info->valid = 0;
                    break;
                }
                p_item_info->setting_info.grp = p_setting->grp;
                p_item_info->setting_info.inf = p_setting->inf;
                p_item_info->setting_info.section = p_setting->section;
            break;    
            default:
            break;
        }
    }
    p_item = &(dnp_map[index].ao_item);         //指向模拟量输出
    DNP_DEBUG("AO number [%u]", p_item->num);
    for(j=0;j<p_item->num;j++)
    {
        p_item_info = &(p_item->item[j]);
        if (p_item_info->valid == 0)
        {           
            DNP_DEBUG("p_item_info of ao item %d is unvalid!\n",j);
            continue;
        }
        if(p_item_info->type != GRP_TYPE_FORWARD)
        {
            p_item_info->p_signal_desc = getSignalDesc(p_item_info->sAddr);
            if(p_item_info->p_signal_desc==NULL)
            {
                DNP_DEBUG("get signal_desc of %s failed!\n",p_item_info->sAddr);
                p_item_info->valid = 0;
                continue;
            }
        }

        // if( (p_item_info->p_signal_desc->show_attr&(1<<FORMAT_CTRL_IEC103)) )
        // {
        //     p_item_info->valid = 1;
        // }
        // else
        // {
        //     p_item_info->valid = 0;
        //     continue;
        // }
        switch(p_item_info->type)
        {
            case GRP_TYPE_TELEREGULATE:
                for(i=0;i<dp->teleregulate_refer_table->num;i++)
                {
                    if(p_map->p_teleregulate_item_index[i]!=0xffff) continue;
                    if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->teleregulate_description[i]))
                    {                    
                        p_map->p_teleregulate_item_index[i] = j;
                        p_item_info->p_logic2comm = &(dp->p_teleregulate_logic2comm[i]);
                        //p_item_info->item_index = i;
                        break;
                    }                
                }
                if(i==dp->teleregulate_refer_table->num)
                {
                    DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
                    p_item_info->valid = 0;
                }
            break;
            case GRP_TYPE_SETTING:
            case GRP_TYPE_PARAMETER:
            case GRP_TYPE_ENABLE_VBI:
                p_setting = getSettingInfoByName(p_item_info->sAddr);            
                if(p_setting==NULL)
                {
                    DNP_DEBUG("getSettingInfoByName of setting %s error\n" ,p_item_info->sAddr);
                    p_item_info->valid = 0;
                    break;
                }
                p_item_info->setting_info.grp = p_setting->grp;
                p_item_info->setting_info.inf = p_setting->inf;
                p_item_info->setting_info.section = p_setting->section;
            default:
            break;
        }
    }

    // p_item = &(dnp_map[index].po_item); //指向脉冲量输出
    // for(j=0;j<p_item->num;j++)
    // {
    //     p_item_info = &(p_item->item[j]);
    //     if (p_item_info->type == GRP_TYPE_EXTEND)
    //     {          
    //         p_item_info->valid = 1;
    //         continue;
    //     }
    //     if (p_item_info->valid == 0)
    //     {           
    //         DNP_DEBUG("p_item_info of bo item %d is unvalid!\n",j);
    //         continue;
    //     }
    //     p_item_info->p_signal_desc = getSignalDesc(p_item_info->sAddr);
    //     if(p_item_info->p_signal_desc==NULL)
    //     {
    //         DNP_DEBUG("get signal_desc of %s failed!\n",p_item_info->sAddr);
    //         p_item_info->valid = 0;
    //         continue;
    //     }
    //     if( (p_item_info->p_signal_desc->show_attr&(1<<FORMAT_CTRL_IEC103)) )
    //     {
    //         p_item_info->valid = 1;
    //     }
    //     else
    //     {
    //         DNP_DEBUG("show_attr of %s 0!\n",p_item_info->sAddr);
    //         p_item_info->valid = 0;
    //         continue;
    //     }
    //     switch(p_item_info->type)
    //     {
    //         case GRP_TYPE_TELEPLUSE:
    //             for(i=0;i<dp->export_refer_table->num;i++)
    //             {
    //                 if(p_map->p_telepluse_item_index[i]!=0xffff) continue;
    //                 if((Uint32)(p_item_info->p_signal_desc) == (Uint32)(dp->export_description[i]))
    //                 {                    
    //                     p_map->p_telepluse_item_index[i] = j;
    //                     p_item_info->p_logic2comm = &(dp->p_export_logic2comm[i]);
    //                     // p_item_info->item_index = i;
    //                     break;
    //                 }                
    //             }
    //             if(i==dp->export_refer_table->num)
    //             {
    //                 DNP_DEBUG("cannot find %s in refer table\n",p_item_info->sAddr);
    //                 p_item_info->valid = 0;
    //             }
    //         break;    
    //         // case GRP_TYPE_SETTING:
    //         // case GRP_TYPE_PARAMETER:
    //         case GRP_TYPE_ENABLE_VBI:
    //             p_setting = getSettingInfoByName(p_item_info->sAddr);            
    //             if(p_setting==NULL)
    //             {
    //                 DNP_DEBUG("getSettingInfoByName of setting %s error\n" ,p_item_info->sAddr);
    //                 p_item_info->valid = 0;
    //                 break;
    //             }
    //             p_item_info->setting_info.grp = p_setting->grp;
    //             p_item_info->setting_info.inf = p_setting->inf;
    //             p_item_info->setting_info.section = p_setting->section;
    //         break;    
    //         default:
    //         break;
    //     }
    // }
    return NORMAL_SUCCESS;
}

char *getTypeStr(int type)
{
    switch(type)
    {
        case GRP_TYPE_UNDEF:
            return "UNDEF";
        case GRP_TYPE_TRIP:
            return "TRIP";
        case GRP_TYPE_SELFSUPERV:
            return "SELFSUPERV";
        case GRP_TYPE_BINARY:
            return "BINARY";
        case GRP_TYPE_ENABLE_BI:
            return "ENABLE_BI";
        case GRP_TYPE_TELEMETER:
            return "TELEMETER";
        case GRP_TYPE_TELECTRL:
            return "TELECTRL";
        case GRP_TYPE_TELEREGULATE:
            return "TELEREGULATE";
        case GRP_TYPE_TELEPLUSE:
            return "TELEPLUSE";
        case GRP_TYPE_ENABLE_VBI:
            return "ENABLE_VBI";
        case GRP_TYPE_MEASURE:
            return "MEASURE";
        case GRP_TYPE_PARAMETER:
            return "PARAMETER";
        case GRP_TYPE_SETTING:
            return "SETTING";
        case GRP_TYPE_FAULTINFO:
            return "FAULTINFO";
        case GRP_TYPE_EXTEND:
            return "EXTEND";
        default:
            return "Unknown type";
    }
}

int initDnpMap(DNP30 *dp)
{
    int i,ret;
    
    // 遍历DNP_MAP_NUM
    for(i=0;i<DNP_MAP_NUM;i++)
    {
        sprintf(dnp_map[i].file_name,"dnp_cfg%d.xml",i);        //构造转发点表名称
        dnp_map[i].exist = 0;
        dnp_map[i].p_trip_item_index = malloc(dp->trip_refer_table->num*sizeof(Uint16));    //动作引用表
        if(dnp_map[i].p_trip_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_trip_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_trip_item_index,0xff,dp->trip_refer_table->num*sizeof(Uint16));

        dnp_map[i].p_selfsuperv_item_index = malloc(dp->selfsuperv_refer_table->num*sizeof(Uint16));    //自检引用表
        if(dnp_map[i].p_selfsuperv_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_selfsuperv_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_selfsuperv_item_index,0xff,dp->selfsuperv_refer_table->num*sizeof(Uint16));

        dnp_map[i].p_binchg_item_index = malloc(dp->binchg_refer_table->num*sizeof(Uint16));        //变为引用表
        if(dnp_map[i].p_binchg_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_binchg_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_binchg_item_index,0xff,dp->binchg_refer_table->num*sizeof(Uint16));

        dnp_map[i].p_telemeter_item_index = malloc(dp->telemeter_refer_table->num*sizeof(Uint16));      //模拟量引用表
        if(dnp_map[i].p_telemeter_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_telemeter_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_telemeter_item_index,0xff,dp->telemeter_refer_table->num*sizeof(Uint16));

        dnp_map[i].p_analog_item_index = malloc(dp->analog_refer_table->num*sizeof(Uint16));
        if(dnp_map[i].p_analog_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_analog_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_analog_item_index,0xff,dp->analog_refer_table->num*sizeof(Uint16));
        
        dnp_map[i].p_fault_info_item_index = malloc(dp->fault_info_refer_table->num*sizeof(Uint16));
        if(dnp_map[i].p_fault_info_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_fault_info_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_fault_info_item_index,0xff,dp->fault_info_refer_table->num*sizeof(Uint16));
        
        dnp_map[i].p_telectrl_item_index = malloc(dp->telectrl_refer_table->num*sizeof(Uint16));
        if(dnp_map[i].p_telectrl_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_telectrl_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_telectrl_item_index,0xff,dp->telectrl_refer_table->num*sizeof(Uint16));
        
        dnp_map[i].p_teleregulate_item_index = malloc(dp->teleregulate_refer_table->num*sizeof(Uint16));
        if(dnp_map[i].p_teleregulate_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_teleregulate_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_teleregulate_item_index,0xff,dp->teleregulate_refer_table->num*sizeof(Uint16));

        //新增
        dnp_map[i].p_telepluse_item_index = malloc(dp->export_refer_table->num*sizeof(Uint16));
        if(dnp_map[i].p_telepluse_item_index==NULL)
        {
            DNP_DEBUG("malloc size for p_teleregulate_item_index failed\n");
            return NORMAL_ERROR;
        }
        memset(dnp_map[i].p_telepluse_item_index,0xff,dp->export_refer_table->num*sizeof(Uint16));

        ret = parseDnpMap(&(dnp_map[i]));       //解析配置文件
        if(ret==-1)
        {
            DNP_DEBUG("parse map %s failed\n",dnp_map[i].file_name);
            continue;
        } 
        else
        {            
            DNP_DEBUG("parse map %s succ\n",dnp_map[i].file_name);
        }        
        // DNP_DEBUG("###DNP MAP %d###\n",i);
        // printXmlMap(&(dnp_map[i]));
        ret = registerDnpMap(dp,i);
        if(ret==NORMAL_ERROR)
        {
            DNP_DEBUG("registerDnpMap %d failed\n",i);
            dnp_map[i].exist = 0;
        }
        else
        {
            DNP_DEBUG("registerDnpMap %d succ\n",i);
        }
    }
    return NORMAL_SUCCESS;
}

