#include"../include/CentralCache.h"
#include"../include/PageCache.h"
#include<unordered_map>
namespace zhouMemoryPool
{
const std::chrono::milliseconds CentralCache::DELAY_INTERVAL_{1000};


CentralCache::CentralCache()
{
    for (auto& ptr:centralFreeList_)
    {
        ptr.store(nullptr,std::memory_order_relaxed);
    }
    for (auto& lock:locks_)
    {
        lock.clear();
    }
    for (auto& count:delayCounts_)
    {
        count.store(0,std::memory_order_relaxed);
    }
    for (auto& time:lastReturnTimes_)
    {
        time=std::chrono::steady_clock::now();
    }
    spanCount_.store(0,std::memory_order_relaxed);
}
void* CentralCache::fetchRange(size_t index)
{
    if (index>=FREE_LIST_SIZE)
    {
        return nullptr;
    }
    // 由于中心缓存只有一个 多线程会并发执行fetchRange 所以要上自旋锁
    while (locks_[index].test_and_set(std::memory_order_acquire))
    {
        // 当前线程主动放弃CPU时间片 避免忙等
        std::this_thread::yield();
    }
    void* result=nullptr;
    try
    {
        // 尝试从中心空闲链表获取内存块
        result=centralFreeList_[index].load(std::memory_order_relaxed);
        if (!result)
        {
            // 如果对应空闲链表为空 需从页缓存取
            size_t size=(index+1)*ALIGNMENT;
            result=fetchFromPageCache(size);
            if (!result)
            {
                // 页缓存获取失败说明内存不足
                locks_[index].clear(std::memory_order_release);
                return nullptr;
            }
            // 分割获取的内存块
            char* start=static_cast<char*>(result);
            // 计算实际分配页数和块数
            size_t numPages=(size<=SPAN_PAGES*PageCache::PAGE_SIZE)?SPAN_PAGES:(size+PageCache::PAGE_SIZE-1)/PageCache::PAGE_SIZE;
            size_t blockNum=(numPages*PageCache::PAGE_SIZE)/size;
            if (blockNum > 1) 
            {  // 确保至少有两个块才构建链表
                for (size_t i = 1; i < blockNum; ++i) 
                {
                    void* current = start + (i - 1) * size;
                    void* next = start + i * size;
                    *reinterpret_cast<void**>(current) = next;
                }
                *reinterpret_cast<void**>(start + (blockNum - 1) * size) = nullptr;
                
                // 保存result的下一个节点
                void* next = *reinterpret_cast<void**>(result);
                // 将result与链表断开
                *reinterpret_cast<void**>(result) = nullptr;
                // 更新中心缓存
                centralFreeList_[index].store(
                    next, 
                    std::memory_order_release
                );
                
                // 使用无锁方式记录span信息
                // 做记录是为了将中心缓存多余内存块归还给页缓存做准备。考虑点：
                // 1.CentralCache 管理的是小块内存，这些内存可能不连续
                // 2.PageCache 的 deallocateSpan 要求归还连续的内存
                size_t trackerIndex = spanCount_++;
                if (trackerIndex < spanTrackers_.size())
                {
                    spanTrackers_[trackerIndex].spanAddr.store(start, std::memory_order_release);
                    spanTrackers_[trackerIndex].numPages.store(numPages, std::memory_order_release);
                    spanTrackers_[trackerIndex].blockCount.store(blockNum, std::memory_order_release); // 共分配了blockNum个内存块
                    spanTrackers_[trackerIndex].freeCount.store(blockNum - 1, std::memory_order_release); // 第一个块result已被分配出去，所以初始空闲块数为blockNum - 1
                }
            }
        }
        else
        {
            void* next=*reinterpret_cast<void**>(result); // 保存result下一个地址
            *reinterpret_cast<void**>(result)=nullptr;
            centralFreeList_[index].store(next,std::memory_order_release);
            SpanTracker* tracker=getSpanTracker(result);
            if (tracker)
            {
                tracker->freeCount.fetch_sub(1,std::memory_order_release);
            }
        }
    }
    catch(...)
    {
        locks_[index].clear(std::memory_order_release);
        throw;
    }
    locks_[index].clear(std::memory_order_release);
    return result;
}
void CentralCache::returnRange(void* start,size_t size,size_t index)
{
    if (!start || index>=FREE_LIST_SIZE)
    {
        return;
    }
    size_t blockSize = (index + 1) * ALIGNMENT;
    size_t blockCount = size / blockSize; 
    // 自旋锁保护
    while (locks_[index].test_and_set(std::memory_order_acquire))
    {
        // 当前线程主动放弃CPU时间片 避免忙等
        std::this_thread::yield();
    }
    try
    {
        // 归还链表到中心缓存
        void* end=start;
        size_t count=1;
        while (*reinterpret_cast<void**>(end)!=nullptr && count<blockCount)
        {
            end=*reinterpret_cast<void**>(end);
            count++;
        }
        void* current=centralFreeList_[index].load(std::memory_order_relaxed);
        *reinterpret_cast<void**>(end)=current; // 头插法
        centralFreeList_[index].store(start,std::memory_order_release);
        // 更新延迟计数
        size_t currentCount=delayCounts_[index].fetch_add(1,std::memory_order_relaxed)+1;
        auto currentTime=std::chrono::steady_clock::now();
        // 是否执行延迟归还
        if (shouldPerformDelayReturn(index,currentCount,currentTime))
        {
            performDelayReturn(index);
        }
    }
    catch(...)
    {
        locks_[index].clear(std::memory_order_release);
        throw;
    }
    locks_[index].clear(std::memory_order_release);    
}
SpanTracker* CentralCache::getSpanTracker(void* blockAddr)
{
    // 遍历spanTrackers
    for (size_t i = 0; i < spanCount_.load(std::memory_order_relaxed); i++)
    {
        void* Addr=spanTrackers_[i].spanAddr.load(std::memory_order_relaxed);
        size_t numPages=spanTrackers_[i].numPages.load(std::memory_order_relaxed);
        if (blockAddr>=Addr && blockAddr<static_cast<char*>(Addr)+numPages*PageCache::PAGE_SIZE)
        {
            return &spanTrackers_[i];
        }
    }
    return nullptr;
}
bool CentralCache::shouldPerformDelayReturn(size_t index,size_t currentCount,std::chrono::steady_clock::time_point currentTime)
{
    // 如果延迟计数大于阈值返回真
    if (currentCount>=MAX_COUNT_DELAY)
    {
        return true;
    }
    // 如果相隔时间太长也返回真
    auto lastTime=lastReturnTimes_[index];
    return (currentTime-lastTime)>=DELAY_INTERVAL_;
}
void CentralCache::performDelayReturn(size_t index)
{
    // 重置延迟计数
    delayCounts_[index].store(0,std::memory_order_relaxed);
    // 更新最后归还时间
    lastReturnTimes_[index]=std::chrono::steady_clock::now();
    // 统计每个span空闲块数
    std::unordered_map<SpanTracker*,size_t> spanFreeCounts_;
    void* currentBlock=centralFreeList_[index].load(std::memory_order_relaxed);
    while (currentBlock)
    {
        SpanTracker* tracker=getSpanTracker(currentBlock);
        if (tracker)
        {
            spanFreeCounts_[tracker]++;
        }
        currentBlock=*reinterpret_cast<void**>(currentBlock);
    }
    // 更新spanTracker空闲块计数
    for (const auto&[tracker,newFreeBlocks]:spanFreeCounts_)
    {
        updateSpanFreeCount(tracker,newFreeBlocks,index);
    }
}
void CentralCache::updateSpanFreeCount(SpanTracker* tracker,size_t newFreeBlocks,size_t index)
{
    // 计算当前空闲块数
    size_t oldFreeBlocks=tracker->freeCount.load(std::memory_order_relaxed);
    size_t curFreeBlocks=oldFreeBlocks+newFreeBlocks;
    tracker->freeCount.store(curFreeBlocks,std::memory_order_release);
    // 如果当前空闲块数等于总块数 说明当前span所有块都空闲 执行归还逻辑
    if (curFreeBlocks==tracker->blockCount)
    {
        // 所有块都是空闲块 说明span中的所有块都被链接在对应index的空闲链表中
        // 因此要遍历空闲链表将所有当前span中的块移除
        void* spanAddr=tracker->spanAddr.load(std::memory_order_relaxed);
        size_t numPages=tracker->numPages.load(std::memory_order_relaxed);
        void* head=centralFreeList_[index].load(std::memory_order_relaxed);
        void* current=head;
        void* prev=nullptr;
        void* newHead=nullptr;
        while (current)
        {
            void* next=*reinterpret_cast<void**>(current);
            // 地址介于之间说明是属于span的块
            if (current>=spanAddr&&current<static_cast<char*>(spanAddr)+numPages*PageCache::PAGE_SIZE)
            {
                if (prev)
                {
                    *reinterpret_cast<void**>(prev)=next;
                }
                else
                {
                    newHead=next;
                }
            }
            else
            {
                prev=current;
            }
            current=next;
        }
        if (newHead)
        {
            centralFreeList_[index].store(newHead);
        }
        else
        {
            centralFreeList_[index].store(head);
        }
        PageCache::getInstance().deallocateSpan(spanAddr,numPages);
    }
}
void* CentralCache::fetchFromPageCache(size_t size)
{
    size_t numPages=(size+PageCache::PAGE_SIZE-1)/PageCache::PAGE_SIZE;
    // TODO 根据大小决定分配策略 小于32KB的统一分配8页(32KB)
    if (size<SPAN_PAGES*PageCache::PAGE_SIZE)
    {
        return PageCache::getInstance().allocateSpan(SPAN_PAGES);
    }
    else
    {
        return PageCache::getInstance().allocateSpan(numPages);
    }
}
CentralCache::~CentralCache()
{

}

}
