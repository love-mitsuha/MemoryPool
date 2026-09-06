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
private:
    /* data */
public:
    // 单例模式
    static CentralCache& getInstance()
    {
        static CentralCache instance;
        return instance;
    }
    void* fetchRange(size_t index);
    void returnRange(void* start,size_t size,size_t index);

private:
    CentralCache(/* args */);
    ~CentralCache();
    // 单例模式下获取span信息
    SpanTracker* getSpanTracker(void* blockAddr);
    void* fetchFromPageCache(size_t size);

private:
    // 中心缓存空闲链表 凡需要访问这个链表都要原子操作
    std::array<std::atomic<void*>,FREE_LIST_SIZE> centralFreeList_;
    // 用于同步的自旋锁 对应每个空闲链表
    std::array<std::atomic_flag,FREE_LIST_SIZE> locks_;
    // 存储span信息
    std::array<SpanTracker,1024> spanTrackers_;
    std::atomic<size_t> spanCount_{0};


};

CentralCache::CentralCache(/* args */)
{
}

CentralCache::~CentralCache()
{
}
