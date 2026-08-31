#include<SizeClass.h>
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
private:
    CentralCache(/* args */);
    ~CentralCache();
};

CentralCache::CentralCache(/* args */)
{
}

CentralCache::~CentralCache()
{
}
