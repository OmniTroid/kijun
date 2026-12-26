// expect: exit 0
// [enum.udecl]/1: a base class's member enumeration designated through a derived class ([class.member.lookup])
struct S { enum class F { b = 2 }; };
struct D : S {};
int main() { using enum D::F; return (int)b == 2 ? 0 : 1; }
