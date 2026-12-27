// expect: exit 3
// [dcl.spec.general]/1, [dcl.inline]/2: a class or an enumeration defined after inline in the decl-specifier-seq
// of an inline variable's definition
inline struct S { int a; } s{1};
inline enum E { e1, e2 } e = e2;
int main() { return s.a + e + 1; }
