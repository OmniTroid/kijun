// expect: exit 0
// [class.member.lookup]/5, [enum.udecl]/2: the using-enum-declarations of two base classes name one enumerator:
// the merge shares the declaration set, `D::a` and `d.a` name it
enum class E { a = 1 };
struct B1 { using enum E; };
struct B2 { using enum E; };
struct D : B1, B2 {};
int main() { D d; return (int)D::a + (int)d.a == 2 ? 0 : 1; }
