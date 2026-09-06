#include<cstddef> //size_t
constexpr size_t ALIGNMENT=8;
constexpr size_t MAX_BYTES=256*1024; // 256KB
constexpr size_t FREE_LIST_SIZE=MAX_BYTES/ALIGNMENT;
constexpr size_t FREE_LIST_THRESHOLD=256;
static const size_t SPAN_PAGES=8; // 一个span有8页



class SizeClass
{
private:
    /* data */
public:
    static size_t getIndex(size_t size)
    {
        return (size+ALIGNMENT-1)/ALIGNMENT-1;
    }
    static size_t roundUp(size_t size)
    {
        return (size+ALIGNMENT-1)/ALIGNMENT;
    }

};