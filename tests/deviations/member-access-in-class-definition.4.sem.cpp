// expect: exit 5
// [expr.ref]/5, /8: a `const` member in the definition of its class: `s.c` is a `const char` lvalue,
// `s.c + 0` an int ([expr.arith.conv]/1)
struct S { const char c; static S s; static const int n = sizeof(s.c) + sizeof(s.c + 0); };
int main() { return S::n; }
