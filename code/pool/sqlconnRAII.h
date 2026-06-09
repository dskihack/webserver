/*
 * @Author       : mark
 * @Date         : 2020-06-19
 * @copyleft Apache 2.0
 */ 

#ifndef SQLCONNRAII_H
#define SQLCONNRAII_H
#include "sqlconnpool.h"

/* 资源在对象构造初始化 资源在对象析构时释放*/
class SqlConnRAII {
public:
    SqlConnRAII(MYSQL** sql, SqlConnPool *connpool) {//为什么用二级指针，因为要修改*sql，要传指针，传值无法改变
        assert(connpool);
        *sql = connpool->GetConn();//首先通过连接池指针去获取一个连接，得到一个连接对象的地址
        sql_ = *sql;//为什么要赋值给其成员，主要是为了在析构时释放连接
        connpool_ = connpool;
    }
    
    ~SqlConnRAII() {
        if(sql_) { connpool_->FreeConn(sql_); }
    }
    
private:
    MYSQL *sql_;
    SqlConnPool* connpool_;
};

#endif //SQLCONNRAII_H