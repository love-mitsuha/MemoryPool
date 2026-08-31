#include<array>
#include<cstddef> //size_t
#include<malloc.h>
#include<SizeClass.h>
#include<Config.h>
// 单例模式
class ThreadCache
{
public:
    // static直接类调用而不需创建实例
    static ThreadCache* getInstance()
    { 
        // thread_local make every thread has one cache
        static thread_local ThreadCache instance;
        return &instance; // return address
    }
    void* allocate(size_t size);
    void deallocate(void* ptr,size_t size);
    void* fetchFromCentralCache(size_t index);
    bool shouldReturnToCentralCache(size_t index);
    void returnToCentralCache(void* start,size_t size);

private:
    // private使外部不能创建实例 只能通过getInstance
    ThreadCache()=default;

private:
    std::array<void*,FREE_LIST_SIZE> freeList_; // 管理不同大小内存块
    std::array<size_t,FREE_LIST_SIZE> freeListSize_; // 自由链表大小统计


};