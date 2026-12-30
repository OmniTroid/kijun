// expect: not in the reference yet
// [expr.new]/10, /20: a new-expression without a new-placement selects operator new(std::size_t), an allocating form, and
// creates an object with dynamic storage duration
#include <new>
int main() { int* p = new int(3); return *p == 3 ? 0 : 1; }
