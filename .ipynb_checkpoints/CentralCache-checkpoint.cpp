#include"CentralCache.h"
#include"PageCache.h"
void* CentralCache::fetchRange(size_t index)
{
    if (index>=FREE_LIST_SIZE)
    {
        return nullptr;
    }
    // 自旋锁保护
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
            size_t numPages=(size<=SPAN_PAGES*PageCache::PAGE_SIZE)?SPAN_PAGES:(size+SPAN_PAGES-1)/PageCache::PAGE_SIZE;
            size_t blockNum=(numPages*PageCache::PAGE_SIZE)/size;
            if (blockNum>1)
            {
                // 构建空闲链表
                char* current=static_cast<char*>(start);
                char* next=current+size;
                for (size_t i = 1; i < blockNum; i++)
                {
                    *reinterpret_cast<void**>(current)=next;
                    current=next;
                    next+=size;
                }
                *reinterpret_cast<void**>(current)=nullptr;
                // 记录下一个内存块位置 取出当前内存块使用
                void* next=*reinterpret_cast<void**>(result);
                *reinterpret_cast<void**>(result)=nullptr;
                // 将指针原子地存储在中心空闲链表中 并保持内存序
                centralFreeList_[index].store(next,std::memory_order_release);
                size_t trackerIndex=spanCount_++;
                if (trackerIndex<spanTrackers_.size())
                {
                    spanTrackers_[trackerIndex].spanAddr.store(start,std::memory_order_release);
                    spanTrackers_[trackerIndex].numPages.store(numPages,std::memory_order_release);
                    spanTrackers_[trackerIndex].blockCount.store(blockNum,std::memory_order_release);
                    spanTrackers_[trackerIndex].freeCount.store(blockNum-1,std::memory_order_release);
                }
                



            }
            

        }
        
    }
    catch(const std::exception& e)
    {
        
    }
    


}
