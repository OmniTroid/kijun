// expect: exit 0
// [enum.udecl]/3 with [class.member.lookup]/3, /4: a derived class finds the enumerators its base class's
// using-enum-declaration names: `D::orange`, `d.apple` and unqualified in a member function
enum class fruit { orange = 1, apple = 2 };
struct S { using enum fruit; };
struct D : S { int h() { return (int)apple; } };
int main() { D d; return (int)D::orange + (int)d.apple + d.h() == 5 ? 0 : 1; }
