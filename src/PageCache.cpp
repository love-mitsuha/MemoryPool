#include"../include/PageCache.h"
#include<sys/mman.h>
#include<string.h>
namespace zhouMemoryPool
{
void* PageCache::allocateSpan(size_t numPages)
{
    // 给PageCache加锁
    std::lock_guard<std::mutex> lock(mutex_);
    // 先在空闲链表找
    auto it=freeSpans_.lower_bound(numPages);
    if (it!=freeSpans_.end())
    {
        Span* span=it->second;
        if (span->next)
        {
            freeSpans_[it->first]=span->next;
        }
        else
        {
            freeSpans_.erase(it);
        }
        if (span->numPages>numPages)
        {
            // 如果span大于需要的页数则分割
            Span* newSpan=new Span;
            newSpan->pageAddr=static_cast<char*>(span->pageAddr)+numPages*PAGE_SIZE;
            newSpan->numPages=span->numPages-numPages;
            newSpan->next=nullptr;
            // 将分割后剩余的部分加入freeSpan中
            auto& list=freeSpans_[newSpan->numPages];
            newSpan->next=list;
            list=newSpan;
            span->numPages=numPages;
        }
        spanMap_[span->pageAddr]=span;
        return span->pageAddr;
    }
    // 空闲链表里没有就从系统申请
    void* memory=systemAlloc(numPages);
    if (!memory) return nullptr;
    Span* span=new Span;
    span->numPages=numPages;
    span->pageAddr=memory;
    span->next=nullptr;
    spanMap_[span->pageAddr]=span;
    return memory;
}
void PageCache::deallocateSpan(void* ptr,size_t numPages)
{
    // 给PageCache加锁
    std::lock_guard<std::mutex> lock(mutex_);
    auto it=spanMap_.find(ptr);
    if (it==spanMap_.end()) return;
    Span* span=it->second;
    // 尝试合并相邻span
    void* nextAddr=static_cast<char*>(span->pageAddr)+span->numPages*PAGE_SIZE;
    auto nextIt=spanMap_.find(nextAddr);
    if (nextIt != spanMap_.end())
    {
        Span* nextSpan = nextIt->second;
        
        // 1. 首先检查nextSpan是否在空闲链表中
        bool found = false;
        auto& nextList = freeSpans_[nextSpan->numPages];
        
        // 检查是否是头节点
        if (nextList == nextSpan)
        {
            nextList = nextSpan->next;
            found = true;
        }
        else if (nextList) // 只有在链表非空时才遍历
        {
            Span* prev = nextList;
            while (prev->next)
            {
                if (prev->next == nextSpan)
                {   
                    // 将nextSpan从空闲链表中移除
                    prev->next = nextSpan->next;
                    found = true;
                    break;
                }
                prev = prev->next;
            }
        }

        // 2. 只有在找到nextSpan的情况下才进行合并
        if (found)
        {
            // 合并span
            span->numPages += nextSpan->numPages;
            spanMap_.erase(nextAddr);
            delete nextSpan;
        }
    }
    // 合并后的span插入空闲span链表中
    auto& list=freeSpans_[span->numPages];
    span->next=list;
    list=span;
}

void* PageCache::systemAlloc(size_t numPages)
{
    size_t size=numPages*PAGE_SIZE;
    // mmap分配内存
    void* ptr=mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr==MAP_FAILED) return nullptr;
    memset(ptr,0,size);
    return ptr;
}
}