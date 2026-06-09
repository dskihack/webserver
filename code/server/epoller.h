/*
 * @Author       : mark
 * @Date         : 2020-06-15
 * @copyleft Apache 2.0
 */ 
#ifndef EPOLLER_H
#define EPOLLER_H

#include <sys/epoll.h> //epoll_ctl()
#include <fcntl.h>  // fcntl()
#include <unistd.h> // close()
#include <assert.h> // close()
#include <vector>
#include <errno.h>

class Epoller {
public:
    explicit Epoller(int maxEvent = 1024);//构造函数，最大能检测的事件的数量，默认是1024

    ~Epoller();

    bool AddFd(int fd, uint32_t events);//往epoll对象中添加要监测的事件fd

    bool ModFd(int fd, uint32_t events);//修改

    bool DelFd(int fd);//从epoll对象删除

    int Wait(int timeoutMs = -1);//调用内核，让内核帮我们监测

    int GetEventFd(size_t i) const;//根据i获取事件的fd

    uint32_t GetEvents(size_t i) const;
        
private:
    int epollFd_;//epoll_create创建一个epoll对象，返回值即epollFd，通过它可以操作epoll对象

    std::vector<struct epoll_event> events_;//检测到的事件的集合（epoll_wait的第二个参数）    
};

#endif //EPOLLER_H