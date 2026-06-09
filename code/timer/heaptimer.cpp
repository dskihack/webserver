/*
 * @Author       : mark
 * @Date         : 2020-06-17
 * @copyleft Apache 2.0
 */ 
#include "heaptimer.h"

void HeapTimer::siftup_(size_t i) {
    assert(i >= 0 && i < heap_.size());
    size_t j = (i - 1) / 2;//得到该结点父结点的索引
    while(j >= 0) {
        if(heap_[j] < heap_[i]) { break; }//判断父结点是不是比当前结点小，如小就不用更换
        SwapNode_(i, j);//如父结点大，就要交换两结点
        i = j;//当前结点的索引变为父结点的索引
        j = (i - 1) / 2;//再往上进行比较
    }
}

void HeapTimer::SwapNode_(size_t i, size_t j) {
    assert(i >= 0 && i < heap_.size());
    assert(j >= 0 && j < heap_.size());
    std::swap(heap_[i], heap_[j]);
    ref_[heap_[i].id] = i;
    ref_[heap_[j].id] = j;
} 

bool HeapTimer::siftdown_(size_t index, size_t n) {
    assert(index >= 0 && index < heap_.size());
    assert(n >= 0 && n <= heap_.size());
    size_t i = index;
    size_t j = i * 2 + 1;//当前结点左子结点的索引
    while(j < n) {
        if(j + 1 < n && heap_[j + 1] < heap_[j]) j++;
        if(heap_[i] < heap_[j]) break;
        SwapNode_(i, j);
        i = j;
        j = i * 2 + 1;
    }
    return i > index;
}

void HeapTimer::add(int id, int timeout, const TimeoutCallBack& cb) {//文件描述符，超时时间，回调（超时后要做什么事情）
    assert(id >= 0);
    size_t i;
    if(ref_.count(id) == 0) {//如没有该文件描述符，就表示是往小根堆中新插入的结点
        /* 新节点：堆尾插入，调整堆 */
        i = heap_.size();//最大索引
        ref_[id] = i;
        heap_.push_back({id, Clock::now() + MS(timeout), cb});//heaptimer.h中的结构体TimerNode；当前的超时时间为当前的系统时间加超时时间
        siftup_(i);//向上调整，跟父亲比较
    } 
    else {
        /* 已有结点：调整堆 */
        i = ref_[id];
        heap_[i].expires = Clock::now() + MS(timeout);
        heap_[i].cb = cb;
        if(!siftdown_(i, heap_.size())) {
            siftup_(i);
        }
    }
}

void HeapTimer::doWork(int id) {
    /* 删除指定id结点，并触发回调函数 */
    if(heap_.empty() || ref_.count(id) == 0) {
        return;
    }
    size_t i = ref_[id];
    TimerNode node = heap_[i];
    node.cb();
    del_(i);
}

void HeapTimer::del_(size_t index) {
    /* 删除指定位置的结点 */
    assert(!heap_.empty() && index >= 0 && index < heap_.size());
    /* 将要删除的结点换到队尾，然后调整堆 */
    size_t i = index;
    size_t n = heap_.size() - 1;
    assert(i <= n);
    if(i < n) {
        SwapNode_(i, n);
        if(!siftdown_(i, n)) {
            siftup_(i);
        }
    }
    /* 队尾元素删除 */
    ref_.erase(heap_.back().id);
    heap_.pop_back();
}

//假如在60s之内有新的数据传输，就要调整超时时间。如本来在11：06超时，但在11：05：30该连接有数据传输，
//就要修改该结点的超时时间，变为11：06：30。修改超时时间后，在堆内的大小改变，就要调整堆
void HeapTimer::adjust(int id, int timeout) {
    /* 调整指定id的结点 */
    assert(!heap_.empty() && ref_.count(id) > 0);
    heap_[ref_[id]].expires = Clock::now() + MS(timeout);;
    siftdown_(ref_[id], heap_.size());//为什么往下调整？因为新的超时时间肯定变大
}

void HeapTimer::tick() {
    /* 清除超时结点 */
    if(heap_.empty()) {
        return;
    }
    while(!heap_.empty()) {
        TimerNode node = heap_.front();//获取第一个结点
        //如果当前结点的超时时间减去当前的系统时间大于0，说明还没有超时
        if(std::chrono::duration_cast<MS>(node.expires - Clock::now()).count() > 0) { 
            break; 
        }
        node.cb();//如超时就执行结点的回调函数，执行关闭连接操作，在webserver::AddClient_
        pop();//从heap_里移除
    }
}

void HeapTimer::pop() {
    assert(!heap_.empty());
    del_(0);//0代表根，最小的在根，每次拿根去比较，只要根超时，就要删除
}

void HeapTimer::clear() {//清空数据
    ref_.clear();
    heap_.clear();
}

int HeapTimer::GetNextTick() {//获取下一个清除的结点
    tick();//先清除现在已有的超时的结点
    size_t res = -1;
    if(!heap_.empty()) {
        res = std::chrono::duration_cast<MS>(heap_.front().expires - Clock::now()).count();
        if(res < 0) { res = 0; }
    }
    return res;
}