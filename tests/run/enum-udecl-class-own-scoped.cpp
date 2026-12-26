// expect: exit 0
// [enum.udecl]/2, [namespace.udecl]/3: a using-enum-declaration of the class's own scoped member enumeration: its
// enumerators, which are no members of the class ([class.mem.general]/3), named in the class scope
struct S { enum class E { a = 1 }; using enum E; int f() { return (int)a; } };
int main() { S s; return s.f() + (int)S::a == 2 ? 0 : 1; }
