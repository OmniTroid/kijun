// expect: ill-formed
// [stmt.pre]/8: each decl-specifier of a condition is a type-specifier or constexpr, not static
int main() { if (static int x = 1) return x; return 0; }
