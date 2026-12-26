// expect: exit 0
// [enum.udecl]/2: a using-enum-declaration of the class's own unscoped member enumeration names its enumerators,
// which are also members of the class ([class.mem.general]/3): no conflict
struct S { enum E { a = 1 }; using enum E; int f() { return a; } };
int main() { S s; return s.f() + S::a == 2 ? 0 : 1; }
