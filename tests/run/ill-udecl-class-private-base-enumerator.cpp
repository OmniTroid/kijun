// expect: ill-formed
// [class.access.base]/5, [class.access.general]/4: as `ill-enum-udecl-class-private-base.cpp` for a member
// using-declarator `using E::a;` (before S35 an unqualified name found through it was not access-checked)
enum class E { a = 1 };
struct B { using E::a; };
struct D : private B {};
struct D2 : D { int f() { return (int)a; } };
int main() {}
