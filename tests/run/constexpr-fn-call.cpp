// expect: exit 3
// [dcl.constexpr]/2, /4: a constexpr function, called at run time as an equivalent non-constexpr function would be;
// [dcl.constexpr]/1: implicitly inline
constexpr int f() { return 3; }
int main() { return f(); }
