// expect: exit 2
// [expr.new]/8 (S64): a bound of zero at run time with a braced-init-list providing for one element is invalid: the
// new-expression throws, no array of no elements is allocated
#include <new>
int main() { int n = 0; try { int* p = new int[n]{1}; delete[] p; return 1; } catch (std::bad_alloc&) { return 2; } }
