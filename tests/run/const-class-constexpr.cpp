// expect: exit 0
// [dcl.spec.general]/1, [dcl.constexpr]/6: a class defined after `constexpr` in a decl-specifier-seq (not in the
// reference before S40)
constexpr struct S { int a; } s{1};
int main() { return s.a - 1; }
