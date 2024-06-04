/*
 * @Author: clay
 * @Date: 2025-03-27 17:19:30
 * @LastEditors: clay
 * @LastEditTime: 2025-03-28 10:03:34
 * @FilePath: \3. ProjectSource\rtpd.hmi\hmi2.1\dnp30\SRC\sys_monitor.c
 * @Description: 
 * 
 * Copyright (c) 2025 by ${git_name_email}, All Rights Reserved. 
 */

 #ifdef _SYSMONITOR

#include "sys_monitor.h"

// 从 /proc/stat 文件获取系统总 CPU 时间
unsigned long long get_total_cpu_time() {
    FILE *fp = fopen("/proc/stat", "r");
    if (fp == NULL) {
        perror("Failed to open /proc/stat");
        return 0;
    }
    char line[256];
    fgets(line, sizeof(line), fp);
    fclose(fp);
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    sscanf(line, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal);
    return user + nice + system + idle + iowait + irq + softirq + steal;
}

// 从 /proc/[pid]/task/[tid]/stat 文件获取线程的 CPU 时间
unsigned long long get_thread_cpu_time(pid_t tid) {
    char path[100];
    snprintf(path, sizeof(path), "/proc/self/task/%d/stat", tid);
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        perror("Failed to open thread stat file");
        return 0;
    }
    char line[256];
    fgets(line, sizeof(line), fp);
    fclose(fp);
    unsigned long long utime, stime;
    int fields = sscanf(line, "%*d %*s %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &utime, &stime);
    if (fields != 2) {
        fprintf(stderr, "Failed to parse thread stat file\n");
        return 0;
    }
    return utime + stime;
}

// 列出进程内所有线程的 ID
void list_threads(pid_t pid, pid_t **threads, int *count) {
    char path[100];
    snprintf(path, sizeof(path), "/proc/%d/task", pid);
    DIR *dir = opendir(path);
    if (dir == NULL) {
        perror("Failed to open task directory");
        return;
    }
    struct dirent *entry;
    int capacity = 10;
    *threads = (pid_t *)malloc(capacity * sizeof(pid_t));
    *count = 0;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_type == DT_DIR) {
            pid_t tid = atoi(entry->d_name);
            if (tid > 0) {
                if (*count >= capacity) {
                    capacity *= 2;
                    *threads = (pid_t *)realloc(*threads, capacity * sizeof(pid_t));
                }
                (*threads)[(*count)++] = tid;
            }
        }
    }
    closedir(dir);
}

// 监控线程 CPU 使用率
void monitor_threads(pid_t pid, int interval) {
    pid_t *threads;
    int thread_count;
    int i;
    list_threads(pid, &threads, &thread_count);

    unsigned long long *prev_thread_cpu_time = (unsigned long long *)calloc(thread_count, sizeof(unsigned long long));
    unsigned long long prev_total_cpu_time = get_total_cpu_time();
    for (i = 0; i < thread_count; i++) {
        prev_thread_cpu_time[i] = get_thread_cpu_time(threads[i]);
    }

    while (1) {
        sleep(interval);
        unsigned long long total_cpu_time = get_total_cpu_time();
        unsigned long long total_cpu_diff = total_cpu_time - prev_total_cpu_time;

        for (i = 0; i < thread_count; i++) {
            unsigned long long thread_cpu_time = get_thread_cpu_time(threads[i]);
            unsigned long long thread_cpu_diff = thread_cpu_time - prev_thread_cpu_time[i];
            double cpu_usage = (double)thread_cpu_diff / total_cpu_diff * 100;
            printf("Thread %d CPU usage: %.2f%%\n", threads[i], cpu_usage);
            prev_thread_cpu_time[i] = thread_cpu_time;
        }
        prev_total_cpu_time = total_cpu_time;
    }

    free(threads);
    free(prev_thread_cpu_time);
}

#endif
