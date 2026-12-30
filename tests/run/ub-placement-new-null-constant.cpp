// expect: undefined
// [expr.new]/22: the null pointer constant 0 converts to void* ([conv.ptr]/1), selecting operator new(std::size_t, void*),
// which returns null
#include <new>
int main() { new (0) int; return 0; }
