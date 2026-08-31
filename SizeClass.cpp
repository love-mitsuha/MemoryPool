#include<SizeClass.h>
size_t SizeClass::getIndex(size_t size)
{
    return (size+7)/ALIGNMENT-1;
}