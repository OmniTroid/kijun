// expect: ill-formed
// [stmt.pre]/8: each decl-specifier of a condition is a type-specifier or constexpr, not thread_local
int main() { if (thread_local int x = 1) return x; return 0; }
