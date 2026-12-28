// expect: ill-formed
// [dcl.constexpr]/1: a constexpr constructor defined without the specifier
struct S { int v; constexpr S(int); };
S::S(int a) : v(a) {}
int main() { S s(3); return s.v - 3; }
