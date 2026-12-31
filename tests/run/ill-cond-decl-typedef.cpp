// expect: ill-formed
// [stmt.pre]/8: each decl-specifier of a condition is a type-specifier or constexpr, not typedef
int main() { while (typedef int T = 0) {} return 0; }
