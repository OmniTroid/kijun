// expect: not in the reference yet
// [expr.new]/20, [new.delete.array] (S64): an array new-expression selecting the nothrow allocating form
#include <new>
int main() { int* p = new (std::nothrow) int[2]; delete[] p; return 0; }
