/*
 * @Author       : mark
 * @Date         : 2020-06-18
 * @copyleft Apache 2.0
 */ 
#include <unistd.h>
#include "server/webserver.h"

int main() {
    /* 守护进程 后台运行 */
    //daemon(1, 0); 

    //将整个web服务器封装成一个类，创建了一个webserver类的对象
    WebServer server(
        //构造函数的参数
        1316, 3, 60000, false,             /* 端口（服务器绑定的端口） ET模式（epoll边沿触发） timeoutMs（超时时间） 优雅退出（是否优雅退出）  */
        3306, "hotanmes", "123", "webserver", /* Mysql配置  端口号、用户名、密码、要连接的数据库的名称 */
        12, 6, true, 1, 1024);             /* 数据库连接池数量（与线程池内线程的数量类似） 线程池数量（线程池内线程的数量） 日志开关 日志等级 日志异步队列容量 */
    server.Start();//启动服务器
} 
  