// expect: ill-formed
// [dcl.constexpr]/1, [basic.def.odr]/13: a constexpr member function is inline, and odr-used it is defined
struct S { constexpr int f() const; };
int main() { S s; return s.f(); }
