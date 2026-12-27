// expect: exit 0
// [class.bit]/4, [expr.assign]/4, [dcl.init.general]/15.9: a value a bit-field cannot represent gives the
// implementation-defined value (MODEL.md 14 [I]: modulo 2^width with the signedness of its type, as Clang and GCC
// compute it, also in their constant evaluators), the same in constant evaluation as at run time (S49)
enum E : unsigned char { x = 1, y = 6 };
struct S { unsigned b : 3; bool f : 1; E e : 2; int s : 3; };
constexpr S s{9, true, y, 4};
static_assert(s.b == 1 && s.f && s.e == 2 && s.s == -4);
S t{9, true, y, 4};
int main() { return (t.b == s.b && t.e == s.e && t.s == s.s ? 0 : 1) + (s.s == -4 ? 0 : 2); }
