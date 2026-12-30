// expect: not in the reference yet
// [over.over]/1 (S67): the address of the allocation function, an overloaded function's name not called
#include <new>
int main() { void* (*f)(std::size_t) = operator new; return f ? 0 : 1; }
