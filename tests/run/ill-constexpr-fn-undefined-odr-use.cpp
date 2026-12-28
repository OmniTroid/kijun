// expect: ill-formed
// [dcl.constexpr]/1, [basic.def.odr]/13: a constexpr function is inline, and odr-used it is defined
constexpr int f();
int main() { return f(); }
