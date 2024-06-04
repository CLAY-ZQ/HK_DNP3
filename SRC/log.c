/*
 * Copyright (c) 2020 rxi
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#include "log.h"

#define MAX_CALLBACKS 32
#define LOG_USE_COLOR

typedef struct {
  log_LogFn fn;
  void *udata;
  int level;
} Callback;

static struct {
  void *udata;
  log_LockFn lock;
  int level;
  bool quiet;
  Callback callbacks[MAX_CALLBACKS];
} L;


// 日志配置常量
#define LOG_MAX_SIZE    32 * 1024 * 1024    // 日志文件最大大小（字节），32M
#define LOG_NAME_PREFIX "dnp_"  // 日志文件前缀
#define LOG_NAME_SUFFIX ".log"      // 日志文件后缀
#define LOG_NUM_DIGITS  3           // 日志文件编号位数（如 001、002）

static int  g_log_num = 1;         // 当前日志文件编号
static FILE *g_log_fp = NULL;      // 当前日志文件指针

static const char *level_strings[] = {
  "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
};

#ifdef LOG_USE_COLOR
static const char *level_colors[] = {
  "\x1b[94m", "\x1b[36m", "\x1b[32m", "\x1b[33m", "\x1b[31m", "\x1b[35m"
};
#endif


static void stdout_callback(log_Event *ev) {
  char buf[16];
  buf[strftime(buf, sizeof(buf), "%H:%M:%S", ev->time)] = '\0';
#ifdef LOG_USE_COLOR
  fprintf(
    ev->udata, "%s %s%-5s\x1b[0m \x1b[90m%s:%d:\x1b[0m ",
    buf, level_colors[ev->level], level_strings[ev->level],
    ev->file, ev->line);
#else
  fprintf(
    ev->udata, "%s %-5s %s:%d: ",
    buf, level_strings[ev->level], ev->file, ev->line);
#endif
  vfprintf(ev->udata, ev->fmt, ev->ap);
  fprintf(ev->udata, "\n");
  fflush(ev->udata);
}


/**
 * @brief 生成日志文件名（如 app_log_001.txt）
 * @param filename 存储文件名的缓冲区
 * @param buf_size 缓冲区大小
 * @param log_num 日志文件编号
 */
static void gen_log_filename(const char *path, char *filename, int buf_size, int log_num) {
    if(path == NULL)
    {
      perror("path is null");
      return;
    }
    snprintf(filename, buf_size, "%s/%s%0*d%s",path, LOG_NAME_PREFIX, LOG_NUM_DIGITS, log_num, LOG_NAME_SUFFIX);
}

/**
 * @brief 切换到新的日志文件
 * @return 成功返回0，失败返回-1
 */
int switch_log_file(void) {
    // 关闭当前日志文件（如果存在）
    if (g_log_fp != NULL) {
        fclose(g_log_fp);
        g_log_fp = NULL;
    }

    // 生成新日志文件名
    char filename[128] = {0};
    gen_log_filename("/home/wave/log", filename, sizeof(filename), g_log_num);

    // 打开新日志文件（追加模式）
    g_log_fp = fopen(filename, "a");
    if (g_log_fp == NULL) {
        fprintf(stderr, "Failed to open log file: %s\n", filename);
        return -1;
    }
    // 日志文件编号自增
    g_log_num++;
    L.callbacks[0].udata = g_log_fp;
    printf("Switched to new log file: %s\n", filename);
    return 0;
}

/**
 * @brief 检查当前日志文件大小，超过阈值则切换
 * @return 成功返回0，失败返回-1
 */
static int check_log_file_size(void) {
    if (g_log_fp == NULL) {
        return switch_log_file(); // 无当前文件，直接创建新文件
    }

    // 移动文件指针到末尾，获取当前文件大小
    if (fseek(g_log_fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "Failed to seek log file\n");
        return -1;
    }

    long file_size = ftell(g_log_fp);
    if (file_size < 0) {
        fprintf(stderr, "Failed to get log file size\n");
        return -1;
    }

    // 恢复文件指针到末尾（保证后续写入追加到末尾）
    fseek(g_log_fp, 0, SEEK_END);

    // 超过阈值则切换文件
    if (file_size >= LOG_MAX_SIZE) {
        return switch_log_file();
    }

    return 0;
}

static void file_callback(log_Event *ev) {
  char buf[64];

  check_log_file_size();  //检查日志文件大小

  buf[strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", ev->time)] = '\0';
  // fprintf(
  //   ev->udata, "%s %-5s %s:%d: ",
  //   buf, level_strings[ev->level], ev->file, ev->line);

  fprintf( ev->udata, "%s",buf);
  vfprintf(ev->udata, ev->fmt, ev->ap);
  fprintf(ev->udata, "\n");
  fflush(ev->udata);
}


static void lock(void)   {
  if (L.lock) { L.lock(true, L.udata); }
}


static void unlock(void) {
  if (L.lock) { L.lock(false, L.udata); }
}


const char* log_level_string(int level) {
  return level_strings[level];
}


void log_set_lock(log_LockFn fn, void *udata) {
  L.lock = fn;
  L.udata = udata;
}


void log_set_level(int level) {
  L.level = level;
}


void log_set_quiet(bool enable) {
  L.quiet = enable;
}


int log_add_callback(log_LogFn fn, void *udata, int level) {
  int i;
  for ( i = 0; i < MAX_CALLBACKS; i++) {
    if (!L.callbacks[i].fn) {
      L.callbacks[i] = (Callback) { fn, udata, level };
      return 0;
    }
  }
  return -1;
}

int log_add_fp(FILE *fp, int level) {
  switch_log_file();
  return log_add_callback(file_callback, g_log_fp, level);
}


static void init_event(log_Event *ev, void *udata) {
  if (!ev->time) {
    time_t t = time(NULL);
    ev->time = localtime(&t);
  }
  ev->udata = udata;
}


void log_log(int level, const char *file, int line, const char *fmt, ...) {
  log_Event ev = {
    .fmt   = fmt,
    .file  = file,
    .line  = line,
    .level = level,
  };

  lock();

  if (!L.quiet && level >= L.level) {
    init_event(&ev, stderr);
    va_start(ev.ap, fmt);
    stdout_callback(&ev);
    va_end(ev.ap);
  }

  int i;
  for (i = 0; i < MAX_CALLBACKS && L.callbacks[i].fn; i++) {
    Callback *cb = &L.callbacks[i];
    if (level >= cb->level) {
      init_event(&ev, cb->udata);
      va_start(ev.ap, fmt);
      cb->fn(&ev);
      va_end(ev.ap);
    }
  }

  unlock();
}
