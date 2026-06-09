/*
 * @Author       : mark
 * @Date         : 2020-06-15
 * @copyleft Apache 2.0
 */ 
#include "httpconn.h"
using namespace std;

const char* HttpConn::srcDir;
std::atomic<int> HttpConn::userCount;
bool HttpConn::isET;

HttpConn::HttpConn() { 
    fd_ = -1;
    addr_ = { 0 };
    isClose_ = true;
};

HttpConn::~HttpConn() { 
    Close(); 
};

void HttpConn::init(int fd, const sockaddr_in& addr) {
    assert(fd > 0);
    userCount++;
    addr_ = addr;
    fd_ = fd;
    writeBuff_.RetrieveAll();
    readBuff_.RetrieveAll();
    isClose_ = false;
    LOG_INFO("Client[%d](%s:%d) in, userCount:%d", fd_, GetIP(), GetPort(), (int)userCount);
}

void HttpConn::Close() {//关闭连接
    response_.UnmapFile();//响应体解除内存映射
    if(isClose_ == false){
        isClose_ = true; 
        userCount--;
        close(fd_);
        LOG_INFO("Client[%d](%s:%d) quit, UserCount:%d", fd_, GetIP(), GetPort(), (int)userCount);
    }
}

int HttpConn::GetFd() const {
    return fd_;
};

struct sockaddr_in HttpConn::GetAddr() const {
    return addr_;
}

const char* HttpConn::GetIP() const {
    return inet_ntoa(addr_.sin_addr);
}

int HttpConn::GetPort() const {
    return addr_.sin_port;
}

ssize_t HttpConn::read(int* saveErrno) {//错误号，传递的是地址，之后可以通过地址修改该值
    ssize_t len = -1;
    do {
        len = readBuff_.ReadFd(fd_, saveErrno);//一个连接对应一个httpconn对象，那么跟客户端通信就有一个文件描述符，即fd_，通过fd_去读数据。从TCP缓冲区读到自己封装的readBuff_里
                                               //面向对象，谁的事情谁负责，缓冲区自己去读数据，封装到自己身上
        if (len <= 0) {
            break;
        }
    } while (isET);//如果是ET模式，要循环把数据读出来；如不是，读一次就可以了
    return len;
}

ssize_t HttpConn::write(int* saveErrno) {//往TCP写缓冲区写数据
    ssize_t len = -1;
    do {
        len = writev(fd_, iov_, iovCnt_);//分散写；文件描述符，分散写的内存块，分散的内存块的数量
        if(len <= 0) {
            *saveErrno = errno;
            break;
        }
        //写出去后，浏览器解析响应报文，把html页面显示出来
        if(iov_[0].iov_len + iov_[1].iov_len  == 0) { break; } /* 传输结束 */
        else if(static_cast<size_t>(len) > iov_[0].iov_len) {
            iov_[1].iov_base = (uint8_t*) iov_[1].iov_base + (len - iov_[0].iov_len);
            iov_[1].iov_len -= (len - iov_[0].iov_len);
            if(iov_[0].iov_len) {
                writeBuff_.RetrieveAll();
                iov_[0].iov_len = 0;
            }
        }
        else {
            iov_[0].iov_base = (uint8_t*)iov_[0].iov_base + len; 
            iov_[0].iov_len -= len; 
            writeBuff_.Retrieve(len);
        }
    } while(isET || ToWriteBytes() > 10240);
    return len;
}

bool HttpConn::process() {//一个连接就会有请求和响应，一次请求对应一次响应，当然不一定只有一次请求和响应
    request_.Init();//请求到了，请求数据读到buffer_里了，请求对象初始化
    if(readBuff_.ReadableBytes() <= 0) {//判断有没有数据可读，如没有
        return false;
    }
    else if(request_.parse(readBuff_)) {//请求对象去解析读缓冲区中读到的数据，如解析成功
        LOG_DEBUG("%s", request_.path().c_str());
        response_.Init(srcDir, request_.path(), request_.IsKeepAlive(), 200);//初始化响应对象
    } else {
        response_.Init(srcDir, request_.path(), false, 400);
    }

    response_.MakeResponse(writeBuff_);//把响应数据放到写缓冲区，即将来用来响应的缓冲区，生成响应的信息
    /* 响应头 */                       //响应数据都在response_对象里
    iov_[0].iov_base = const_cast<char*>(writeBuff_.Peek());//iov_为HttpConn内的成员
    iov_[0].iov_len = writeBuff_.ReadableBytes();
    iovCnt_ = 1;

    /* 文件 */
    if(response_.FileLen() > 0  && response_.File()) {
        iov_[1].iov_base = response_.File();
        iov_[1].iov_len = response_.FileLen();
        iovCnt_ = 2;//内存块大小为2
    }
    LOG_DEBUG("filesize:%d, %d  to %d", response_.FileLen() , iovCnt_, ToWriteBytes());
    return true;
}
