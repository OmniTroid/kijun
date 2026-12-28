// expect: ill-formed
// [dcl.spec.general]/2: at most one of constexpr, consteval and constinit in a decl-specifier-seq, on a constructor (S51)
struct S { constexpr constexpr S() {} };
int main() { S s; return 0; }
