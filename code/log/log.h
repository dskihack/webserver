/*
 * @Author       : mark
 * @Date         : 2020-06-16
 * @copyleft Apache 2.0
 */ 
#ifndef LOG_H
#define LOG_H

#include <mutex>
#include <string>
#include <thread>
#include <sys/time.h>
#include <string.h>
#include <stdarg.h>           // vastart va_end
#include <assert.h>
#include <sys/stat.h>         //mkdir
#include "blockqueue.h"
#include "../buffer/buffer.h"

class Log {
public:
    void init(int level, const char* path = "./log", 
                const char* suffix =".log",
                int maxQueueCapacity = 1024);

    static Log* Instance();
    static void FlushLogThread();

    void write(int level, const char *format,...);
    void flush();

    int GetLevel();
    void SetLevel(int level);
    bool IsOpen() { return isOpen_; }
    
private:
    Log();
    void AppendLogLevelTitle_(int level);
    virtual ~Log();
    void AsyncWrite_();

private:
    static const int LOG_PATH_LEN = 256;//日志的路径长度
    static const int LOG_NAME_LEN = 256;//日志的文件名称长度
    static const int MAX_LINES = 50000;//最大行，即一个日志文件最多只能保存五万行数据

    const char* path_;//路径
    const char* suffix_;//前缀

    int MAX_LINES_;

    int lineCount_;//当前日志已经写了多少行
    int toDay_;//记录当天日期，当日期发生改变时，就要新建一个日志文件

    bool isOpen_;
 
    Buffer buff_;//存放日志的内容，写日志往buff_里写
    int level_;//日志级别
    bool isAsync_;//是否异步

    FILE* fp_;//文件指针，用于操作文件
    std::unique_ptr<BlockDeque<std::string>> deque_;//阻塞队列 
    std::unique_ptr<std::thread> writeThread_;//写的子线程
    std::mutex mtx_;
};

//宏函数,传递日志级别和格式  因为是单例，获取一下实例；写日志；刷新；没必要写while(0),因为只执行一次
#define LOG_BASE(level, format, ...) \
    do {\
        Log* log = Log::Instance();\
        if (log->IsOpen() && log->GetLevel() <= level) {\
            log->write(level, format, ##__VA_ARGS__); \
            log->flush();\
        }\
    } while(0);

//设置级别，第三个参数是获取多个参数用的
#define LOG_DEBUG(format, ...) do {LOG_BASE(0, format, ##__VA_ARGS__)} while(0);
#define LOG_INFO(format, ...) do {LOG_BASE(1, format, ##__VA_ARGS__)} while(0);
#define LOG_WARN(format, ...) do {LOG_BASE(2, format, ##__VA_ARGS__)} while(0);
#define LOG_ERROR(format, ...) do {LOG_BASE(3, format, ##__VA_ARGS__)} while(0);

#endif //LOG_H