// expect: ill-formed
// [stmt.pre]/8: each decl-specifier of a condition is a type-specifier or constexpr, not inline
int main() { for (; inline int k = 0;) {} return 0; }
