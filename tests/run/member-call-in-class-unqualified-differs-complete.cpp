// expect: exit 1
// [class.member.lookup]/6: the unqualified `f(1)` in the member-specification of S finds only
// `f(long)`, declared before it; from a complete-class context it would also find `f(int)`. Ill-formed,
// no diagnostic required: the parser's unqualified lookups are not compared with the complete class's,
// and the call selects `f(long)`, as Clang and GCC select it (MODEL.md 14, [I])
struct S { static int f(long) { return 1; } static inline int x = f(1); static int f(int) { return 2; } };
int main() { return S::x; }
