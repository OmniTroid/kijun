// expect: ill-formed
// [expr.const.core]/2, [expr.static.cast]/12 (S70): the void* operand points to s, whose type S is not similar to int, so the
// conversion is not a core constant expression, though its result points to s.a, pointer-interconvertible with s
struct S { int a; };
constexpr int f() { S s{3}; int* p = static_cast<int*>(static_cast<void*>(&s)); return *p; }
static_assert(f() == 3);
int main() { return 0; }
