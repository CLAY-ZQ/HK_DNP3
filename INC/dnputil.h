/*
 * @Author: clay
 * @Date: 2025-06-16 17:09:17
 * @LastEditors: clay
 * @LastEditTime: 2024-02-08 09:32:57
 * @FilePath: \3.ProjectSource\rtpd.hmi\hmi2.1\dnp30\INC\dnputil.h
 * @Description: 
 * 
 * Copyright (c) 2025 by ${git_name_email}, All Rights Reserved. 
 */
#ifndef _DNP_UTIL_H
#define _DNP_UTIL_H

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>


int parse_colon_separated_string(const char *input, char ***fields);
int map_double_to_int16(double x, uint8_t sampChannleType);
uint32_t read_file_with_cat(const char *file_path);
void floatToBytes(float num, unsigned char bytes[4]);
char* IPAddrToString(uint32_t ipaddr, char *string);


















#endif