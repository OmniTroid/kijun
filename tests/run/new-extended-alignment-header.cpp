// expect: exit 0
// [expr.new]/20 (S78): with <new> the first argument list (std::size_t, std::align_val_t) selects its declaration of operator
// new(std::size_t, std::align_val_t); a destructor that is not trivial runs before operator delete(void*, std::size_t,
// std::align_val_t) ([expr.delete]/6, /9)
#include <new>
int d = 0;
struct alignas(32) S { int v = 3; ~S() { d = 4; } };
int main() { S* p = new S; int r = p->v; delete p; return r + d - 7; }
