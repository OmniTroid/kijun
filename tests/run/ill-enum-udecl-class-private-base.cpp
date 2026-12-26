// expect: ill-formed
// [class.access.base]/5, [class.access.general]/4: the enumerator found through a public using-enum-declaration
// of `B`, a private base class of `D`, is not accessible as a member of `D2` (unqualified, in a member function)
enum class E { a = 2 };
struct B { using enum E; };
struct D : private B { };
struct D2 : D { int f() { return (int)a; } };
int main() {}
