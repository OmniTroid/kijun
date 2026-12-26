// expect: exit 0
// [class.member.lookup]/3, /4: the enumerator a using-enum-declaration of the derived class names hides the base
// class's data member of its name
enum class E { a = 2 };
struct B { int a = 7; };
struct D : B { using enum E; int f() { return (int)a; } };
int main() { D d; return d.f() == 2 ? 0 : 1; }
