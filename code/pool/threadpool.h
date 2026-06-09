/*
 * @Author       : mark
 * @Date         : 2020-06-15
 * @copyleft Apache 2.0
 */ 

#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <mutex>//互斥锁
#include <condition_variable>//条件变量
#include <queue>//工作队列
#include <thread>//线程（之前用的是linux的库，这里用的是c++本身就有的库，有些用法可能不同）
#include <functional>//回调
class ThreadPool {//线程池类，c++11、14
public:
    //构造函数，explict防止构造函数操作时隐式转换
    explicit ThreadPool(size_t threadCount = 8): pool_(std::make_shared<Pool>()) {//默认创建八个线程，对成员pool_初始化
            //assert(threadCount > 0);//测试
            //创建threadcount个子线程
            for(size_t i = 0; i < threadCount; i++) {
                //thread后的（）内的代码即每个线程创建出来后将要执行的代码
                std::thread([pool = pool_] {//创建线程，把成员pool_赋值给了变量pool（lamada）
                    std::unique_lock<std::mutex> locker(pool->mtx);//创建了一个锁locker，用pool->mtx初始化
                    while(true) {//死循环，每个线程创建出来后要不断地从队列中取数据
                        if(!pool->tasks.empty()) {//如果任务队列不空
                            auto task = std::move(pool->tasks.front());//从任务队列中取第一个任务
                            pool->tasks.pop();//取出任务后再将其从队列中移除
                            //用unlock、lock对共享资源（队列）加锁解锁，线程同步
                            locker.unlock();
                            task();//任务将要执行的代码，用到了functional头文件
                            locker.lock();
                        } 
                        else if(pool->isClosed) break;//如果任务队列为空，判断线程池是否关闭。如关闭，break跳出线程执行的代码，
                                                      //即while循环，该线程执行完，走到detach，该线程被销毁
                        else pool->cond.wait(locker);//如任务队列为空且线程池没有关闭，条件变量去wait，调用wait会在此处阻塞，那么什么时候被唤醒？
                                                     //往队列添加任务，有一个线程唤醒后就去执行while
                    }
                }).detach();//设置线程分离，不需要父线程去释放
            }
    }

    //无参默认构造函数
    ThreadPool() = default;

    ThreadPool(ThreadPool&&) = default;
    
    //析构函数
    ~ThreadPool() {
        if(static_cast<bool>(pool_)) {
            {
                std::lock_guard<std::mutex> locker(pool_->mtx);
                pool_->isClosed = true;//将isClosed置为true，表示将要关闭线程池了
            }
            pool_->cond.notify_all();//关闭线程池后将所有当前休眠的线程都唤醒，唤醒后再执行while循环，
                                     //判断isClosed为true,就break跳出while循环，线程代码执行完毕，因为
                                     //设置了detach，会自动释放资源
        }
    }

    template<class F>
    //往队列添加任务
    void AddTask(F&& task) {
        {
            std::lock_guard<std::mutex> locker(pool_->mtx);
            pool_->tasks.emplace(std::forward<F>(task));//把任务添加到任务队列
        }
        pool_->cond.notify_one();//添加任务后就对条件变量notify_one，去唤醒一个睡眠的线程去消费，对应上面的wait
                                 //添加一个就唤醒一个
    }

private:
    //结构体，池子（类型）
    struct Pool {
        std::mutex mtx;//互斥锁
        std::condition_variable cond;//条件变量
        bool isClosed;//池子是否关闭
        std::queue<std::function<void()>> tasks;//队列（保存的是任务（函数））
    };
    std::shared_ptr<Pool> pool_;//定义了一个上面结构体类型的线程池
};


#endif //THREADPOOL_H