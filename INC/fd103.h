/* +--------------------------------------------------------------------------+
 * |   FILE  NAME             :  Fd.h                                         |
 * |                                                                          |
 * |   PRINCIPAL AUTHOR       :  UAPC Group ,Nari                             |
 * |                                                                          |
 * |   SUBSYSTEM NAME         :  UAPC                                         |
 * |                                                                          |
 * |   MODULE NAME            :  Master part of board communication           |
 * |                                                                          |
 * |   LANGUAGE               :  C                                            |
 * |                                                                          |
 * |   TARGET ENVIRONMENT     :  ANY                                          |
 * |                                                                          |
 * |   DATE OF FIRST RELEASE  :  2005/6/23                                    |
 * |                                                                          |
 * |   DESCRIPTION            :  general structure, macro and constant        |
 * |                             definitions                                  |
 * |                                                                          |
 * +--------------------------------------------------------------------------+
 *
 *     CHANGE RECORD :
 * +--------------------------------------------------------------------------+
 * |   VERSION       |        DATE          |         DESCRIPTION OF          |
 * |                 |                      |             CHANGE              |
 * +-----------------|----------------------|---------------------------------+
 * |       0.9       |     2005/10/10       | original is created.            |
 * +--------------------------------------------------------------------------+
 * |       0.94      |     2006/01/10       | unite version  to 0.94          |
 * |                 |                      |                                 |
 * |                 |                      |                                 |
 * +--------------------------------------------------------------------------+
 */
 
#ifndef _FD103_H
#define _FD103_H

#ifdef __cplusplus
extern "C" {
#endif

#include <sys/time.h>
#include <sys/types.h>

int kill(pid_t pid, int sig);
#define MAX_FD103       64
#define MAX_FD103_BUF_LEN       (16*1024)

typedef struct
{
    int     active;
    int     fd;
    int     rd_cursor;
    char    buf[MAX_FD103_BUF_LEN];
    void    (*read)(void *);
    void    *arg;
    time_t  last_active_time;
}FD103;

extern FD103   fdt_103[MAX_FD103];
extern void fd103Select();
extern void initFd103Node();
extern void enableFd103Node();
extern void disableOneFd103Node(int fd);
extern int  fd103IsActive(int fd);
extern int  addFd103Node(int fd,void (*func)(void *),void *arg,int is_active_now);
extern int  delFd103Node(int fd);
extern void updateFd103ActiveTime(int fd);

//#ifndef MASTER
//extern void addTimerTask(unsigned long period,void (*func)(void *),void *arg);
//#endif

#ifdef __cplusplus
}
#endif

#endif  /*__FD103_H*/
