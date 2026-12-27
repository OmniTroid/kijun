// expect: ill-formed
// [expr.const.core]/2: the lvalue-to-rvalue conversion of a non-active member of a union
union U { int a; char c; };
constexpr U u = {5};
constexpr int x = u.c;
int main() { return x; }
