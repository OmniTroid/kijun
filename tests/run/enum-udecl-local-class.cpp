// expect: exit 0
// [enum.udecl]/2 in a local class, of its own scoped member enumeration
int main() { struct S { enum class E { a = 2 }; using enum E; }; return (int)S::a == 2 ? 0 : 1; }
