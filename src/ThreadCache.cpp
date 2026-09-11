#include"../include/ThreadCache.h"
#include"../include/CentralCache.h"
namespace zhouMemoryPool
{
void* ThreadCache::allocate(size_t size)
{
    // 0大小分配最小单位
    if (size==0)
    {
        size=ALIGNMENT;
    }
    // 如果超过最大限制 使用操作系统分配内存
    if (size>MAX_BYTES)
    {
        return malloc(size);
    }
    size_t index=SizeClass::getIndex(size);
    freeListSize_[index]--;
    // 若自由链表不为空 则直接取用自由链表中的块
    if (void* ptr=freeList_[index])
    {
        // freeList中存放各个大小的空闲块链的头结点地址 空闲块中前几个字节存放下一个空闲块的地址
        // 地址都为void*类型
        // 已经得到当前空闲块的地址ptr 需要将freeList_[index]设置成下一个空闲块的地址
        // 因此空闲块中的内容是void* 而ptr作为空闲块的地址此时解释为void**
        // 然后为了得到void**指向地址的内容 在前面加上*
        // 即reinterpret_cast<void**>(ptr)得到了解释为void**的ptr 前面加上*后得到下一块空闲块的地址
        freeList_[index]=*reinterpret_cast<void**>(ptr);
        return ptr;
    }
    // 从中心缓存取缓存块
    return fetchFromCentralCache(index);
}
void* ThreadCache::fetchFromCentralCache(size_t index)
{
    // 从中心缓存批量获取内存
    void* start=CentralCache::getInstance().fetchRange(index);
    if (!start) return nullptr; // 如果获取不到说明内存空间不足
    // 取第一个返回 其余加入空闲链表
    void* result=start;
    freeList_[index]=*reinterpret_cast<void**>(start);

    // 更新自由链表大小
    size_t batchNum = 0;
    void* current = start; // 从start开始遍历

    // 计算从中心缓存获取的内存块数量
    while (current != nullptr)
    {
        batchNum++;
        current = *reinterpret_cast<void**>(current); // 遍历下一个内存块
    }

    // 更新freeListSize_，增加获取的内存块数量
    freeListSize_[index] += batchNum;
    return result;
}
void ThreadCache::deallocate(void* ptr,size_t size)
{
    if (size>MAX_BYTES)
    {
        free(ptr);
        return;
    }
    size_t index=SizeClass::getIndex(size);
    // 在ptr指向的内存块的开头存入空闲链表当前块的地址 相当于next
    // 然后将空闲链表当前块的地址改为ptr 实现将ptr插入空闲链表中
    *reinterpret_cast<void**>(ptr)=freeList_[index];
    freeList_[index]=ptr;
    // 更新对应自由链表长度
    freeListSize_[index]++;
    if (shouldReturnToCentralCache(index))
    {
        // 这里使用的size是用户层面的 即未进行内存对齐的大小
        returnToCentralCache(freeList_[index],size);
    }

}
bool ThreadCache::shouldReturnToCentralCache(size_t index)
{
    // 超过阈值则需要返回中心缓存
    return (freeListSize_[index]>FREE_LIST_THRESHOLD);
}
void ThreadCache::returnToCentralCache(void* start,size_t size)
{
    // 根据大小计算对应索引
    size_t index=SizeClass::getIndex(size);
    // 获取对齐后实际块大小
    size_t alignedSize=SizeClass::roundUp(size);
    // 获取内存块总数
    size_t totalNum=freeListSize_[index];
    if (totalNum<=1) return; // 如果总数只有一个则不归还

    // 将四分之一保留在空闲链表中 其余返回给中心缓存
    size_t keepNum=std::max(totalNum/4,size_t(1));
    size_t returnNum=totalNum-keepNum;
    // 将内存块串成链表
    char* current=static_cast<char*>(start);
    char* splitNode=current; // 分割的节点
    for (size_t i = 0; i < keepNum-1; i++)
    {
        // 指向下一个node
        splitNode=reinterpret_cast<char*>(*reinterpret_cast<void**>(splitNode));
        if (splitNode==nullptr)
        {
            // 如果链表提前结束 更新实际的返回数量
            returnNum=totalNum-(i+1);
            break;
        }
    }
    if (splitNode!=nullptr)
    {
        // 获得splitNode的下一空闲块地址
        void* nextNode=*reinterpret_cast<void**>(splitNode);
        *reinterpret_cast<void**>(splitNode)=nullptr; // 断开splitNode
        // 更新空闲链表
        freeList_[index]=start;
        // 更新空闲链表计数
        freeListSize_[index]=keepNum;
        //剩余部分返回给中心缓存
        if (returnNum>0 && nextNode!=nullptr)
        {
            CentralCache::getInstance().returnRange(nextNode,returnNum*alignedSize,index);
        }
    }
}
}