// expect: ill-formed
// [basic.life]/9, /10, [dcl.type.cv]/4 (S62): s is transparently replaceable by the const S the placement new-expression
// creates (complete objects of the same type ignoring top-level cv), so `s.v = 3` modifies a const object, undefined behavior,
// which a core constant expression does not evaluate ([expr.const.core]/2)
#include <new>
struct S { int v; };
constexpr int f() { S s{1}; new (&s) const S{2}; s.v = 3; return s.v; }
static_assert(f() == 3);
int main() { return 0; }
