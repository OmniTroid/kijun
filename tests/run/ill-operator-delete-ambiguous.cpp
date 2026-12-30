// expect: ill-formed
// [over.match.best.general]/3, [conv.integral], [conv.ptr]/1 (S67): with <new>, 0 converts to std::size_t and, a null pointer
// constant, to void*, both conversions, so operator delete(void*, std::size_t) and operator delete(void*, void*) are equally good
#include <new>
int main() { void* p = operator new(4); operator delete(p, 0); return 0; }
