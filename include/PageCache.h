#pragma once
#include<cstddef>
#include<map>
#include<mutex>
namespace zhouMemoryPool
{
class PageCache
{
public:
    static const size_t PAGE_SIZE=4096; // 一个页面为4096KB
    static PageCache& getInstance()
    {
        static PageCache instance;
        return instance;
    }
    // 最佳适配策略
    void* allocateSpan(size_t numPages);
    void deallocateSpan(void* ptr,size_t numPages);

private:
    PageCache()=default;
    ~PageCache()=default;
    // freeSpan中没有合适大小的空闲span时直接从系统申请
    void* systemAlloc(size_t numPages);
private:
    struct Span
    {
        void* pageAddr;
        size_t numPages;
        Span* next;
    };
    // 页数映射到span链表的指针 维护空闲span
    std::map<size_t,Span*> freeSpans_;
    // 页号到span的映射 记录已分配的span 用于回收
    std::map<void*,Span*>spanMap_;
    std::mutex mutex_;
};
}

