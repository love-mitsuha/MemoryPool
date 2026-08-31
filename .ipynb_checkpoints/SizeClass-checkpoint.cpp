#include<SizeClass.h>
size_t SizeClass::getIndex(size_t size)
{
    return (size+ALIGNMENT-1)/ALIGNMENT-1;
}
size_t SizeClass::roundUp(size_t size)
{
    return (size+ALIGNMENT-1)/ALIGNMENT;
}