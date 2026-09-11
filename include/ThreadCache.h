#pragma once
#include"Config.h"
#include<array>
#include<cstddef> //size_t
#include<malloc.h>
namespace zhouMemoryPool
{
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
    

private:
    // private使外部不能创建实例 只能通过getInstance
    ThreadCache()
    {
        freeList_.fill(nullptr);
        freeListSize_.fill(0);
    }
    // 从中心缓存中批量获取内存
    void* fetchFromCentralCache(size_t index);
    // 判断是否要将自由链表中的内存块返回给中心缓存
    bool shouldReturnToCentralCache(size_t index);
    // 将ThreadFreeList_中的空闲块部分返回给中心缓存
    void returnToCentralCache(void* start,size_t size);
    
private:
    std::array<void*,FREE_LIST_SIZE> freeList_; // 管理不同大小内存块
    std::array<size_t,FREE_LIST_SIZE> freeListSize_; // 自由链表大小统计

};
}