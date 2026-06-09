/*
 * @Author       : mark
 * @Date         : 2020-06-17
 * @copyleft Apache 2.0
 */ 

#include "sqlconnpool.h"
using namespace std;

//构造函数，对这两个成员初始化
SqlConnPool::SqlConnPool() {
    useCount_ = 0;
    freeCount_ = 0;
}

SqlConnPool* SqlConnPool::Instance() {
    static SqlConnPool connPool;//创建一个静态实例
    return &connPool;
}

void SqlConnPool::Init(const char* host, int port,
            const char* user,const char* pwd, const char* dbName,
            int connSize = 10) {//池子里默认创建10个连接
    assert(connSize > 0);
    for (int i = 0; i < connSize; i++) {
        MYSQL *sql = nullptr;//一个mysql的连接
        sql = mysql_init(sql);
        if (!sql) {
            LOG_ERROR("MySql init error!");
            assert(sql);
        }
        sql = mysql_real_connect(sql, host,
                                 user, pwd,
                                 dbName, port, nullptr, 0);//连接数据库
        if (!sql) {
            LOG_ERROR("MySql Connect error!");
        }
        connQue_.push(sql);//push进连接队列
    }
    MAX_CONN_ = connSize;//最大连接数，为10
    sem_init(&semId_, 0, MAX_CONN_);//初始化信号量，初始值为10
}

MYSQL* SqlConnPool::GetConn() {
    MYSQL *sql = nullptr;
    if(connQue_.empty()){
        LOG_WARN("SqlConnPool busy!");
        return nullptr;
    }
    sem_wait(&semId_);//如senId_大于0，就往下执行，并把该值减1；如小于等于0，就在这里等待，表示没有可以取的连接
    {
        lock_guard<mutex> locker(mtx_);
        sql = connQue_.front();
        connQue_.pop();
    }
    return sql;
}

void SqlConnPool::FreeConn(MYSQL* sql) {
    assert(sql);
    lock_guard<mutex> locker(mtx_);
    connQue_.push(sql);//释放连接时将其放进池子
    sem_post(&semId_);//将信号量加1，表示连接池里的连接又多了一个
}

void SqlConnPool::ClosePool() {//关闭池子
    lock_guard<mutex> locker(mtx_);
    while(!connQue_.empty()) {
        auto item = connQue_.front();
        connQue_.pop();
        mysql_close(item);//关闭连接
    }
    mysql_library_end();//将mysql整体资源关闭        
}

int SqlConnPool::GetFreeConnCount() {
    lock_guard<mutex> locker(mtx_);
    return connQue_.size();
}

SqlConnPool::~SqlConnPool() {
    ClosePool();
}
