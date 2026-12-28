// expect: ill-formed
// [dcl.constexpr]/1: a constexpr assignment operator defined without the specifier
struct S { int v; constexpr S& operator=(const S& o); };
S& S::operator=(const S& o) { v = o.v + 1; return *this; }
int main() { return 0; }
