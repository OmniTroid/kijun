// expect: exit 0
// [namespace.udecl]/16, [class.access.base]/5: a protected using-enum-declaration's enumerators in a member of
// a derived class
enum class fruit { orange = 1 };
class S { protected: using enum fruit; };
struct D : S { int f() { return (int)orange; } };
int main() { D d; return d.f() == 1 ? 0 : 1; }
