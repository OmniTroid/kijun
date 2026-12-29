// expect: exit 3
// [class.union.general]/2, [intro.object]/12, [dcl.constexpr]/4: the constructor's body makes the union's member b active by
// assignment; the result object's constituent values are those of the active member, folded as written through it
union U { int a; float b; };
struct S { U u; int k; constexpr S(int x) : u{.a = 0}, k(x) { u.b = 2.0f; } };
constexpr S s(3);
static_assert(s.u.b == 2.0f);
int main() { return s.k; }
