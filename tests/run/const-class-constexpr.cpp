// expect: not in the reference yet
// [dcl.constexpr]: a class defined after `constexpr` in a decl-specifier-seq
constexpr struct S { int a; } s{1};
int main() { return s.a - 1; }
