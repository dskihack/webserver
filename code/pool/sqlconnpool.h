/*
 * @Author       : mark
 * @Date         : 2020-06-16
 * @copyleft Apache 2.0
 */ 
#ifndef SQLCONNPOOL_H
#define SQLCONNPOOL_H

#include <mysql/mysql.h>
#include <string>
#include <queue>
#include <mutex>
#include <semaphore.h>
#include <thread>
#include "../log/log.h"

class SqlConnPool {
public:
    static SqlConnPool *Instance();//公共方法

    MYSQL *GetConn();//获取mysql连接
    void FreeConn(MYSQL * conn);//释放数据库连接（并不是真的释放，而是再次放在池子里）
    int GetFreeConnCount();//获取空闲用户数

    void Init(const char* host, int port,
              const char* user,const char* pwd, 
              const char* dbName, int connSize);//主机名，端口，用户名，密码，数据库名，连接数量
    void ClosePool();

private:
    SqlConnPool();//构造函数
    ~SqlConnPool();

    int MAX_CONN_;//最大连接数（数据库数量）
    int useCount_;//当前用户数（当前有几个用户连接到mysql）
    int freeCount_;//空闲用户数（如支持十个用户连接数据库，当前有三个连接，则空闲七个）

    std::queue<MYSQL *> connQue_;//队列（保存的是mysql指针，用来操作数据库）
    std::mutex mtx_;//互斥锁
    sem_t semId_;//信号量（同线程池，生产者消费者模型）
};


#endif // SQLCONNPOOL_H