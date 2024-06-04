#include "dnputil.h"

// 解析冒号分隔的字符串，返回字段数量
int parse_colon_separated_string(const char *input, char ***fields) 
{
    if (input == NULL || fields == NULL) {
        return -1;
    }

    // 复制输入字符串以便修改
    char *str = strdup(input);
    if (str == NULL) {
        return -1;
    }

    // 计算字段数量
    int field_count = 0;
    char *token = strtok(str, ":");
    while (token != NULL) {
        field_count++;
        token = strtok(NULL, ":");
    }

    // 分配字段数组内存
    *fields = (char **)malloc((field_count + 1) * sizeof(char *));
    if (*fields == NULL) {
        free(str);
        return -1;
    }

    // 重新复制输入字符串以便再次解析
    free(str);
    str = strdup(input);
    if (str == NULL) {
        free(*fields);
        return -1;
    }

    // 解析并存储每个字段
    int i = 0;
    token = strtok(str, ":");
    while (token != NULL) 
    {
        // 为每个字段分配内存并复制内容
        (*fields)[i] = strdup(token);
        if ((*fields)[i] == NULL) {
            // 内存分配失败，清理已分配的内存
            int j = 0;
            for (j = 0; j < i; j++) {
                free((*fields)[j]);
            }
            free(*fields);
            free(str);
            return -1;
        }
        i++;
        token = strtok(NULL, ":");
    }
    (*fields)[i] = NULL; // 末尾添加NULL标记

    free(str);
    return field_count;
}

/**
 * @brief   采样值线性映射
 * @param   采样值
 * @param   采用通道类型 [0:{-1 ~ 1v} 1: {-10 ~ 10v} 2:{-20 ~ 20ma}]
 */
int map_double_to_int16(double x, uint8_t sampChannleType) {
    // 边界检查：将输入值限制在 [-20.0, 20.0] 范围内
    if (x < -20.0) {
        x = -20.0;
    } else if (x > 20.0) {
        x = 20.0;
    }

    // 线性映射公式计算
    double scaled = 0;
    switch (sampChannleType)
    {
    case 0:
    {
        scaled = ((x + 1.0) / 2.0) * 65535.0 - 32767.0;
        break;
    }
    case 1:
    {
        scaled = ((x + 10.0) / 20.0) * 65535.0 - 32767.0;
        break;
    }
    case 2:
    {
        scaled = ((x + 20.0) / 40.0) * 65535.0 - 32767.0;
        break;
    }
    default:
        break;
    }
    // 四舍五入为整数并返回
    return (int)round(scaled);
    
    // 计算映射常数
    // const double scale = 65535.0 / 40.0; // 1638.375
    // const double offset = -32768.0;
    
    // // 执行线性映射：y = (x + 20) * scale + offset
    // double temp = (x + 20.0) * scale + offset;
    
    // // 四舍五入到最接近的整数
    // int16_t result = round(temp);
    // printf("result[%d] \n", result);
    
    // // 安全边界检查（防止浮点舍入误差导致越界）
    // if (result > 32767.0) {
    //     result = 32767.0;
    // } else if (result < -32768.0) {
    //     result = -32768.0;
    // }
    
    // return result;
}

// 使用popen执行cat命令读取文件内容
#define BUFFER_SIZE 1024
uint32_t read_file_with_cat(const char *file_path) 
{
    if (file_path == NULL) {
        fprintf(stderr, "错误：文件路径不能为空\n");
        return 0;
    }

    // 构建cat命令
    char command[BUFFER_SIZE];
    uint8_t IRIGB_IS_VALID = 0;
    uint8_t SYNC_OK_IS_VALID = 0;
    uint32_t pps_tick_avg = 0;  //默认值
    snprintf(command, sizeof(command), "cat %s", file_path);

    // 执行命令并获取输出流
    FILE *fp = popen(command, "r");
    if (fp == NULL) {
        perror("popen 失败");
        return 0;
    }

    // 读取命令输出
    char buffer[BUFFER_SIZE];
    // printf("文件 %s 的内容如下：\n", file_path);
    // printf("----------------------------------------\n");
    
    while (fgets(buffer, sizeof(buffer), fp) != NULL) {
        // 输出读取到的内容
        // printf("%s", buffer);
        uint8_t *p = strstr(buffer, "IRIGB_MCPU");
        if(p != NULL)
        {
            // printf("found IRIGB_MCPU \n");
            IRIGB_IS_VALID = 1;
        }
        p = strstr(buffer, "sync_ok=");
        if(p != NULL)
        {
            // printf("found SYNC_OK_IS_VALID \n");
            p += strlen("sync_ok=");
            int sync_ok_status = atoi(p);
            if (sync_ok_status == 1)
            {
                SYNC_OK_IS_VALID = 1;
            }
        }
        if ((IRIGB_IS_VALID == 1) && (SYNC_OK_IS_VALID == 1))
        {
            /* code */
            p = strstr(buffer, "pps_tics_avg=");
            if (p != NULL)
            {
                p += strlen("pps_tics_avg=");
                uint32_t tmp= atoi(p);
                if((tmp <= 20001000) && (tmp >= 19999000))
                {
                    pps_tick_avg = tmp;
                }
                // printf("pps_tick_avg [%ld] \n", pps_tick_avg);
                break;
            }
        }
    }

    // printf("----------------------------------------\n");

    // 检查命令执行状态
    int status = pclose(fp);
    if (status == -1) {
        perror("pclose 失败");
    } else if (WEXITSTATUS(status) != 0) {
        fprintf(stderr, "命令执行失败，退出状态：%d\n", WEXITSTATUS(status));
    }
    return pps_tick_avg;
}

void floatToBytes(float num, unsigned char bytes[4]) {
    int i;
    unsigned char *p = (unsigned char*)&num;
    bytes[0] = p[0];
    bytes[1] = p[1];
    bytes[2] = p[2];
    bytes[3] = p[3];
}

char* IPAddrToString(uint32_t ipaddr, char *string)
{
    memset(string, 0, strlen(string));
    sprintf(string, "%d.%d.%d.%d", ((ipaddr >> 24) & 0xff), 
                                   ((ipaddr >> 16) & 0xff),
                                   ((ipaddr >> 8) & 0xff),
                                   (ipaddr & 0xff));
    return string;
}