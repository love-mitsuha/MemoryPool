#include<cstddef>
class PageCache
{
private:
    /* data */
public:
    static const size_t PAGE_SIZE=4096; // 一个页面为4096KB
    PageCache(/* args */);
    ~PageCache();
};

PageCache::PageCache(/* args */)
{
}

PageCache::~PageCache()
{
}
