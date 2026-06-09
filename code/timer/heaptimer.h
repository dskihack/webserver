/*
 * @Author       : mark
 * @Date         : 2020-06-17
 * @copyleft Apache 2.0
 */ 
#ifndef HEAP_TIMER_H
#define HEAP_TIMER_H

#include <queue>
#include <unordered_map>
#include <time.h>
#include <algorithm>
#include <arpa/inet.h> 
#include <functional> 
#include <assert.h> 
#include <chrono>
#include "../log/log.h"

typedef std::function<void()> TimeoutCallBack;
typedef std::chrono::high_resolution_clock Clock;
typedef std::chrono::milliseconds MS;
typedef Clock::time_point TimeStamp;

struct TimerNode {
    int id;//文件描述符
    TimeStamp expires;//超时时间
    TimeoutCallBack cb;//回调
    bool operator<(const TimerNode& t) {//重载<运算符
        return expires < t.expires;//比较当前的超时时间和要比较的结点的超时时间
    }
};
class HeapTimer {
public:
    HeapTimer() { heap_.reserve(64); }

    ~HeapTimer() { clear(); }
    
    void adjust(int id, int newExpires);

    void add(int id, int timeOut, const TimeoutCallBack& cb);

    void doWork(int id);

    void clear();

    void tick();

    void pop();

    int GetNextTick();

private:
    void del_(size_t i);//删除元素，i为索引
    
    void siftup_(size_t i);//插入元素时先插入在小根堆的右下方，要保证小根堆根节点最小，要往上比较调整

    bool siftdown_(size_t index, size_t n);//往下调整

    void SwapNode_(size_t i, size_t j);//交换结点

    std::vector<TimerNode> heap_;//小根堆

    std::unordered_map<int, size_t> ref_;//文件描述符：索引对应的关系
};

#endif //HEAP_TIMER_H