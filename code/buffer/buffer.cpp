/*
 * @Author       : mark
 * @Date         : 2020-06-26
 * @copyleft Apache 2.0
 */ 
#include "buffer.h"

//构造函数，buffer_初始化为1024
Buffer::Buffer(int initBuffSize) : buffer_(initBuffSize), readPos_(0), writePos_(0) {}

size_t Buffer::ReadableBytes() const {//可读的数据大小
    return writePos_ - readPos_;
}
size_t Buffer::WritableBytes() const {//可写的数据大小
    return buffer_.size() - writePos_;
}

size_t Buffer::PrependableBytes() const {//前面可用的空间
    return readPos_;//readPos_前面的数据已经解析完毕，那么可以利用这部分空间
}

const char* Buffer::Peek() const {
    return BeginPtr_() + readPos_;
}

void Buffer::Retrieve(size_t len) {
    assert(len <= ReadableBytes());
    readPos_ += len;
}

void Buffer::RetrieveUntil(const char* end) {
    assert(Peek() <= end );
    Retrieve(end - Peek());
}

void Buffer::RetrieveAll() {
    bzero(&buffer_[0], buffer_.size());
    readPos_ = 0;
    writePos_ = 0;
}

std::string Buffer::RetrieveAllToStr() {
    std::string str(Peek(), ReadableBytes());
    RetrieveAll();
    return str;
}

const char* Buffer::BeginWriteConst() const {
    return BeginPtr_() + writePos_;
}

char* Buffer::BeginWrite() {
    return BeginPtr_() + writePos_;
}

void Buffer::HasWritten(size_t len) {
    writePos_ += len;//buffer_写进len大小的字节后，要改变一下writePos_的位置
} 

void Buffer::Append(const std::string& str) {
    Append(str.data(), str.length());
}

void Buffer::Append(const void* data, size_t len) {
    assert(data);
    Append(static_cast<const char*>(data), len);
}

//Append(buff,len-writable);  buff为临时数组，len-writable为要往临时数组中写的字节数
void Buffer::Append(const char* str, size_t len) {
    assert(str);
    EnsureWriteable(len);//此处的len为len-writable
    std::copy(str, str + len, BeginWrite());//将长度为str+len的临时数组buff中的数据拷贝到BeginWrite(),即起始写的位置
    HasWritten(len);
}

void Buffer::Append(const Buffer& buff) {
    Append(buff.Peek(), buff.ReadableBytes());
}

void Buffer::EnsureWriteable(size_t len) {
    if(WritableBytes() < len) {
        MakeSpace_(len);//新增加len大小的空间
    }
    assert(WritableBytes() >= len);
}

ssize_t Buffer::ReadFd(int fd, int* saveErrno) {
    char buff[65535];//临时的数组，保证能够把所有的数据都读出来，一次请求的数据基本都能接收到
    struct iovec iov[2];//该结构体有两个成员，一个是个内存地址，表示从哪开始读；另一个是内存大小
    const size_t writable = WritableBytes();
    /* 分散读， 保证数据全部读完 */
    //要指定两块地址，一块为1024的buffer_的地址，一块为上面的char数组的地址；从TCP缓冲区读数据，
    //先往buffer_写，满了之后再往buff里写
    iov[0].iov_base = BeginPtr_() + writePos_;//writePos_初始为0，表示往buffer_写了多少数据，下次再写就从下一个空位开始写
    iov[0].iov_len = writable;//可写的字节数，即1024减去已经写的字节数
    iov[1].iov_base = buff;
    iov[1].iov_len = sizeof(buff);

    const ssize_t len = readv(fd, iov, 2);//分散读
    if(len < 0) {//出错
        *saveErrno = errno;
    }
    else if(static_cast<size_t>(len) <= writable) {//如读到的字节数小于等于可写的字节数，就可以往buffer_里写
        writePos_ += len;
    }
    else {//如读到的字节数大于可写的字节数
        writePos_ = buffer_.size();//1024
        Append(buff, len - writable);
    }
    return len;
}

ssize_t Buffer::WriteFd(int fd, int* saveErrno) {
    size_t readSize = ReadableBytes();
    ssize_t len = write(fd, Peek(), readSize);
    if(len < 0) {
        *saveErrno = errno;
        return len;
    } 
    readPos_ += len;
    return len;
}

char* Buffer::BeginPtr_() {
    return &*buffer_.begin();
}

const char* Buffer::BeginPtr_() const {
    return &*buffer_.begin();
}

void Buffer::MakeSpace_(size_t len) {
    if(WritableBytes() + PrependableBytes() < len) {//可写字节数加上可扩展字节数小于要写入的字节数len
        buffer_.resize(writePos_ + len + 1);//调整buffer_大小
    } 
    else {//如果够装临时数组buff中的元素
        size_t readable = ReadableBytes();
        std::copy(BeginPtr_() + readPos_, BeginPtr_() + writePos_, BeginPtr_());//将从buffer_中从readPos_开始到结尾的空间移到头部，从0到readPos_的空间移到尾部，那么元素就写到尾部的新空间里
        readPos_ = 0;
        writePos_ = readPos_ + readable;
        assert(readable == ReadableBytes());
    }
}