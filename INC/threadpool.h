#include <pthread.h>

/**
 * 线程池工作节点
*/
struct job
{
    void* (*callback_function)(void *arg);    //回调函数
    void *arg;                                //回调函数参数
    struct job *next;                         //链表
};

struct threadpool
{
    int thread_num;                   //线程池中线程个数
    int queue_max_num;                //队列最大节点数
    struct job *head;                 //链表头
    struct job *tail;                 //ָ链表尾
    pthread_t *pthreads;              //线程ID
    pthread_mutex_t mutex;            //互斥量
    pthread_cond_t queue_empty;       //队列空条件变量
    pthread_cond_t queue_not_empty;   //队列非空条件变量
    pthread_cond_t queue_not_full;    //队列非满条件变量
    int queue_cur_num;                //队列当前节点数
    int queue_close;                  //队列关闭
    int pool_close;                   //线程池关闭
};

/**
 * @brief   线程池初始化
*/
extern struct threadpool* threadpool_init(int thread_num, int queue_max_num);

/**
 * @brief   往线程池加入一个工作节点
*/
extern int threadpool_add_job(struct threadpool *pool, void* (*callback_function)(void *arg), void *arg);

/**
 * @brief   线程池销毁
*/
int threadpool_destroy(struct threadpool *pool);

/**
 * @brief   线程处理函数
*/
void* threadpool_function(void* arg);
