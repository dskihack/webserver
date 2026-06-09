/*
 * @Author       : mark
 * @Date         : 2020-06-17
 * @copyleft Apache 2.0
 */

#include "webserver.h"

using namespace std;

//构造函数
WebServer::WebServer(
            int port, int trigMode, int timeoutMS, bool OptLinger,
            int sqlPort, const char* sqlUser, const  char* sqlPwd,
            const char* dbName, int connPoolNum, int threadNum,
            bool openLog, int logLevel, int logQueSize):
            port_(port), openLinger_(OptLinger), timeoutMS_(timeoutMS), isClose_(false),
            timer_(new HeapTimer()), threadpool_(new ThreadPool(threadNum)), epoller_(new Epoller())
    {
    srcDir_ = getcwd(nullptr, 256);//获取当前工作路径
    assert(srcDir_);
    strncat(srcDir_, "/resources/", 16);//将当前工作路径与/resources/拼接起来，即服务器资源的路径
    //每个客户端连接进来后，都会封装成HttpConn类的对象，保存到map里
    HttpConn::userCount = 0;//对HttpConn类的对象的成员初始化
    HttpConn::srcDir = srcDir_;
    SqlConnPool::Instance()->Init("localhost", sqlPort, sqlUser, sqlPwd, dbName, connPoolNum);

    //初始化事件的模式
    InitEventMode_(trigMode);
    //初始化套接字，用于网络通信s
    if(!InitSocket_()) { isClose_ = true;}//如果没有初始化成功，就关闭服务器

    //初始化日志
    if(openLog) {//判断是否要打开日志
        Log::Instance()->init(logLevel, "./log", ".log", logQueSize);//获取一个实例并初始化
        if(isClose_) { LOG_ERROR("========== Server init error!=========="); }
        else {
            LOG_INFO("========== Server init ==========");
            LOG_INFO("Port:%d, OpenLinger: %s", port_, OptLinger? "true":"false");
            LOG_INFO("Listen Mode: %s, OpenConn Mode: %s",
                            (listenEvent_ & EPOLLET ? "ET": "LT"),
                            (connEvent_ & EPOLLET ? "ET": "LT"));
            LOG_INFO("LogSys level: %d", logLevel);
            LOG_INFO("srcDir: %s", HttpConn::srcDir);
            LOG_INFO("SqlConnPool num: %d, ThreadPool num: %d", connPoolNum, threadNum);
        }
    }
}

WebServer::~WebServer() {
    close(listenFd_);
    isClose_ = true;
    free(srcDir_);
    SqlConnPool::Instance()->ClosePool();
}

//设置监听的文件描述符和通信的文件描述符的模式
void WebServer::InitEventMode_(int trigMode) {
    listenEvent_ = EPOLLRDHUP;//监听文件描述符要设置的事件，设置成EPOLLRDHUP，即检测对方有没有正常关闭
    connEvent_ = EPOLLONESHOT | EPOLLRDHUP;//对于连接客户端的文件描述符，设置成所示事件
    switch (trigMode)//判断传递进来的值
    {
    case 0:
        break;
    case 1:
        connEvent_ |= EPOLLET;//连接的文件描述符加上ET模式（结合非阻塞用while循环把数据一次都读出来），监听的文件描述符默认是LT模式
        break;
    case 2:
        listenEvent_ |= EPOLLET;
        break;
    case 3:
        listenEvent_ |= EPOLLET;
        connEvent_ |= EPOLLET;
        break;
    default:
        listenEvent_ |= EPOLLET;
        connEvent_ |= EPOLLET;
        break;
    }
    HttpConn::isET = (connEvent_ & EPOLLET);//按位与判断是不是ET模式
}

void WebServer::Start() {//在主线程运行
    int timeMS = -1;  /* epoll wait timeout == -1 无事件将阻塞 */
    if(!isClose_) { LOG_INFO("========== Server start =========="); }
    while(!isClose_) {//只要服务器没有关闭就会一直运行，因为要一直调用epoll去检测有没有数据到达
        if(timeoutMS_ > 0) {
            timeMS = timer_->GetNextTick();
        }
        int eventCnt = epoller_->Wait(timeMS);//不断调用epoll_wait去监测文件描述符有数据到达了，检测到有多少个事件
        for(int i = 0; i < eventCnt; i++) {
            /* 处理事件 */
            int fd = epoller_->GetEventFd(i);
            uint32_t events = epoller_->GetEvents(i);
            if(fd == listenFd_) {//说明检测到监听的文件描述符有数据，代表有新的客户端连接
                DealListen_();//处理监听的操作，接收客户端连接
            }
            else if(events & (EPOLLRDHUP | EPOLLHUP | EPOLLERR)) {//连接出现了一些错误
                assert(users_.count(fd) > 0);
                CloseConn_(&users_[fd]);//关闭连接
            }
            else if(events & EPOLLIN) {
                assert(users_.count(fd) > 0);
                DealRead_(&users_[fd]);//处理读操作
            }
            else if(events & EPOLLOUT) {
                assert(users_.count(fd) > 0);
                DealWrite_(&users_[fd]);//处理写操作
            } else {
                LOG_ERROR("Unexpected event");
            }
        }
    }
}

void WebServer::SendError_(int fd, const char*info) {
    assert(fd > 0);
    int ret = send(fd, info, strlen(info), 0);//send同write，给fd写数据info
    if(ret < 0) {
        LOG_WARN("send error to client[%d] error!", fd);
    }
    close(fd);//关闭客户端连接
}

void WebServer::CloseConn_(HttpConn* client) {
    assert(client);
    LOG_INFO("Client[%d] quit!", client->GetFd());
    epoller_->DelFd(client->GetFd());//先从epoller_对象身上把对应的文件描述符删掉
    client->Close();//client即HttpConn对象
}

void WebServer::AddClient_(int fd, sockaddr_in addr) {
    assert(fd > 0);
    users_[fd].init(fd, addr);//users是map集合，保存客户端连接的信息
    //当有客户端连接进来时，就要把客户端对应的文件描述符和超时时间添加到timer_里，当超时时间到了后，就调用CloseConn_关闭连接
    if(timeoutMS_ > 0) {
        timer_->add(fd, timeoutMS_, std::bind(&WebServer::CloseConn_, this, &users_[fd]));
    }
    epoller_->AddFd(fd, EPOLLIN | connEvent_);//把新连接进来的fd添加到epoll对象身上，新连接进来的客户端让epoll监测是否有数据到达
    SetFdNonblock(fd);
    LOG_INFO("Client[%d] in!", users_[fd].GetFd());
}

void WebServer::DealListen_() {
    struct sockaddr_in addr;//保存连接的客户端的信息
    socklen_t len = sizeof(addr);
    do {
        int fd = accept(listenFd_, (struct sockaddr *)&addr, &len);
        if(fd <= 0) { return;}//连接失败
        else if(HttpConn::userCount >= MAX_FD) {//连接成功，判断当前用户连接的客户端的数量是否大于最大连接数
            SendError_(fd, "Server busy!");//给fd发送数据
            LOG_WARN("Clients is full!");
            return;
        }
        AddClient_(fd, addr);//添加客户端
    } while(listenEvent_ & EPOLLET);//用dowhile说明之前的代码一定会执行一次，while条件为监听的事件是否设置的是ET模式，
                                    //如果是ET模式，要用while循环把所有数据都读出来
}

void WebServer::DealRead_(HttpConn* client) {//把客户端的信息传递进去
    assert(client);
    ExtentTime_(client);
    threadpool_->AddTask(std::bind(&WebServer::OnRead_, this, client));//采用reactor模式，把任务交给线程池的子线程去处理，即放到队列里
                                            //往线程池追加一个任务，当线程池中的某个线程拿到该任务后，就去执行OnRead_
}

void WebServer::DealWrite_(HttpConn* client) {
    assert(client);
    ExtentTime_(client);
    threadpool_->AddTask(std::bind(&WebServer::OnWrite_, this, client));//子线程去执行OnWrite_
}

void WebServer::ExtentTime_(HttpConn* client) {//调整新的超时时间
    assert(client);
    if(timeoutMS_ > 0) { timer_->adjust(client->GetFd(), timeoutMS_); }
}

//在子线程执行
void WebServer::OnRead_(HttpConn* client) {//一个连接就有一个请求和一个响应，所以这里面有请求对象和响应对象
    assert(client);
    int ret = -1;
    int readErrno = 0;
    ret = client->read(&readErrno);//读取客户端的数据，数据读到了client对象的readBuff_成员里
    if(ret <= 0 && readErrno != EAGAIN) {//read读取有问题
        CloseConn_(client);
        return;
    }
    //业务逻辑的处理（流程：先读取客户端的数据，再处理业务逻辑，即解析http请求，封装成响应的数据）
    OnProcess(client);
}

void WebServer::OnProcess(HttpConn* client) {
    if(client->process()) {//客户端处理业务逻辑
        epoller_->ModFd(client->GetFd(), connEvent_ | EPOLLOUT);
    } else {
        epoller_->ModFd(client->GetFd(), connEvent_ | EPOLLIN);
    }
}

void WebServer::OnWrite_(HttpConn* client) {
    assert(client);
    int ret = -1;
    int writeErrno = 0;
    ret = client->write(&writeErrno);
    if(client->ToWriteBytes() == 0) {
        /* 传输完成 */
        if(client->IsKeepAlive()) {
            OnProcess(client);
            return;
        }
    }
    else if(ret < 0) {
        if(writeErrno == EAGAIN) {
            /* 继续传输 */
            epoller_->ModFd(client->GetFd(), connEvent_ | EPOLLOUT);
            return;
        }
    }
    CloseConn_(client);
}

/* Create listenFd */
bool WebServer::InitSocket_() { 
    int ret;
    struct sockaddr_in addr;//socket地址，封装协议、端口、IP等信息
    if(port_ > 65535 || port_ < 1024) {
        LOG_ERROR("Port:%d error!",  port_);
        return false;
    }
    addr.sin_family = AF_INET;//IPv4
    addr.sin_addr.s_addr = htonl(INADDR_ANY);//INADDR_ANY表示任何可以绑定的IP地址
    addr.sin_port = htons(port_);
    struct linger optLinger = { 0 };
    if(openLinger_) {
        /* 优雅关闭: 直到所剩数据发送完毕或超时 */
        optLinger.l_onoff = 1;
        optLinger.l_linger = 1;
    }

    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if(listenFd_ < 0) {
        LOG_ERROR("Create socket error!", port_);
        return false;
    }

    ret = setsockopt(listenFd_, SOL_SOCKET, SO_LINGER, &optLinger, sizeof(optLinger));
    if(ret < 0) {
        close(listenFd_);
        LOG_ERROR("Init linger error!", port_);
        return false;
    }

    int optval = 1;
    /* 端口复用P57 */
    /* 只有最后一个套接字会正常接收数据。 */
    ret = setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, (const void*)&optval, sizeof(int));
    if(ret == -1) {
        LOG_ERROR("set socket setsockopt error !");
        close(listenFd_);
        return false;
    }

    ret = bind(listenFd_, (struct sockaddr *)&addr, sizeof(addr));
    if(ret < 0) {
        LOG_ERROR("Bind Port:%d error!", port_);
        close(listenFd_);
        return false;
    }

    ret = listen(listenFd_, 6);
    if(ret < 0) {
        LOG_ERROR("Listen port:%d error!", port_);
        close(listenFd_);
        return false;
    }
    //epoller_是当前对象的成员，要检测listenFd_是否有数据到达，有数据到达则说明有客户端连接
    ret = epoller_->AddFd(listenFd_,  listenEvent_ | EPOLLIN);
    if(ret == 0) {
        LOG_ERROR("Add listen error!");
        close(listenFd_);
        return false;
    }
    SetFdNonblock(listenFd_);//P23 设置监听描述符非阻塞
    LOG_INFO("Server port:%d", port_);
    return true;
}

int WebServer::SetFdNonblock(int fd) {
    assert(fd > 0);
    return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}


