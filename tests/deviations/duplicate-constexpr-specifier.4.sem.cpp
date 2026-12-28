// expect: ill-formed
// [dcl.spec.general]/2: at most one of constexpr, consteval and constinit in a decl-specifier-seq, on a function (S51)
constexpr constexpr int f() { return 1; }
int main() { return f() - 1; }
