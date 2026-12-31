// expect: ill-formed
// [stmt.pre]/8: each decl-specifier of a condition is a type-specifier or constexpr, not extern
int main() { switch (extern int x = 1) { default: break; } return 0; }
