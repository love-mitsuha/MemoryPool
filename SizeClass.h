#include<cstddef> //size_t
#include<Config.h>
class SizeClass
{
private:
    /* data */
public:
    static std::size_t getIndex(size_t size);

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
