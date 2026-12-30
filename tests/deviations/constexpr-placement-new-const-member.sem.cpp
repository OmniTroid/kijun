// expect: exit 5
// [basic.life]/9 (S62): a const member of a complete object that is not const is transparently replaceable by an object of its
// type (the second bullet asks only that the complete object not be const), and creating it is no modification
// ([dcl.type.cv]/4), so the placement new-expression is a core constant expression ([expr.const.core]/2)
#include <new>
struct S { const int c; int k; };
constexpr int f() { S s{1, 2}; new (const_cast<int*>(&s.c)) int(5); return s.c; }
static_assert(f() == 5);
int main() { return f(); }
