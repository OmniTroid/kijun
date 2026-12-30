// expect: not in the reference yet
// [expr.new]/20, [new.delete.single]/5 (S63): a placement new-expression selecting the nothrow allocating form
#include <new>
int main() { std::nothrow_t nt; int* p = new (nt) int(1); int r = *p; delete p; return r - 1; }
