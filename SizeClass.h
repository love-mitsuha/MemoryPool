#include<cstddef> //size_t
#include<Config.h>
class SizeClass
{
private:
    /* data */
public:
    static size_t getIndex(size_t size);
    static size_t roundUp(size_t size);

private:
    SizeClass(/* args */);
    ~SizeClass();
};

SizeClass::SizeClass(/* args */)
{
}

SizeClass::~SizeClass()
{
}
