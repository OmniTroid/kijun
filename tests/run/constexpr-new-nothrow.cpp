// expect: exit 4
// [expr.const.core]/2 (S65): operator new(std::size_t, const std::nothrow_t&) is a replaceable global allocation function
// ([new.delete.single]/5, /9, [replacement.functions]), so the new-expression is allowed, its storage deallocated within the
// evaluation by the delete-expression
#include <new>
constexpr int f() { int* p = new (std::nothrow) int(4); int v = *p; delete p; return v; }
int main() { constexpr int v = f(); return v; }
