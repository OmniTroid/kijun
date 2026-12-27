// expect: exit 0
// [dcl.spec.general]/1: static, constexpr and inline after a type name or a class-specifier or enum-specifier at
// namespace scope, as if written first ([dcl.stc]/4, [dcl.constexpr]/1, [dcl.inline]/1)
struct S { int a; };
namespace N { struct T { int b; }; }
S constexpr s{1};
S static x;
int inline f() { return 1; }
S inline g() { return S{2}; }
int const static constexpr y = 1;
unsigned static int z;
S static inline t{};
N::T static constexpr nt{3};
struct U { int a; } static constexpr tt{4};
enum E { e1 = 5 } static constexpr ee = e1;
const S static constexpr cs{6};
static_assert(s.a == 1 && y == 1 && nt.b == 3 && tt.a == 4 && ee == 5 && cs.a == 6);
int main() { return f() + g().a + x.a + z + t.a - 3; }
