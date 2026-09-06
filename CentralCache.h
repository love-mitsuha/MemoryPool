#include"Config.h"
#include<cstddef>
#include<atomic>
#include<array>
#include<thread>
// 中心缓存管理一块内存span
// SpanTracker用于记录span信息
struct SpanTracker
{
    std::atomic<void*> spanAddr{nullptr};
    std::atomic<size_t> numPages{0};
    std::atomic<size_t> blockCount{0};
    std::atomic<size_t> freeCount{0};
};
// 管理从PageCache获取的页面
// 为多个Thread提供内存
class CentralCache
{
public:
    // 单例模式
    static CentralCache& getInstance()
    {
        static CentralCache instance;
        return instance;
    }
    // 从中心缓存获取内存块返回给线程缓存 内存的交换体现在各自空闲链表的内存块上
    void* fetchRange(size_t index);
    // 将线程缓存内存块归还给中心缓存
    void returnRange(void* start,size_t size,size_t index);
    // 更新spanTracker的空闲块计数
    void updateSpanFreeCount(SpanTracker* tracker,size_t newFreeBlocks,size_t index);

private:
    CentralCache(/* args */);
    ~CentralCache();
    // 根据地址确定空闲块属于哪个span
    SpanTracker* getSpanTracker(void* blockAddr);
    // 中心缓存从页缓存中取span
    void* fetchFromPageCache(size_t size);


private:
    // 中心缓存空闲链表 凡需要访问这个链表都要原子操作
    std::array<std::atomic<void*>,FREE_LIST_SIZE> centralFreeList_;
    // 用于同步的自旋锁 对应每个空闲链表
    std::array<std::atomic_flag,FREE_LIST_SIZE> locks_;
    // 存储span信息
    std::array<SpanTracker,1024> spanTrackers_;
    std::atomic<size_t> spanCount_{0};
    // 延迟归还成员信息
    static const size_t MAX_COUNT_DELAY=48; // 最大延迟计数
    std::array<std::atomic<size_t>,FREE_LIST_SIZE>delayCounts_; // 每种block的延迟计数
    std::array<std::chrono::steady_clock::time_point,FREE_LIST_SIZE> lastReturnTimes_;
    static const std::chrono::microseconds DELAY_INTERVAL_;

    // 判断是否需要执行延迟归还
    bool shouldPerformDelayReturn(size_t index,size_t currentCount,std::chrono::steady_clock::time_point currentTime);
    // 将CentralFreeList中的空闲块归还 但归还的操作仅是更新spanTracker中的空闲块计数 然后释放链表头指针
    void performDelayReturn(size_t index);
};

CentralCache::CentralCache(/* args */)
{
}

CentralCache::~CentralCache()
{
}
