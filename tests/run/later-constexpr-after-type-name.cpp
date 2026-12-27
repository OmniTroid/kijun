// expect: not in the reference yet
// [dcl.spec.general]/1: constexpr after a type name in a decl-specifier-seq
struct S { int a; };
S constexpr s{1};
int main() { return s.a - 1; }
