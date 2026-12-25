// expect: exit 1
// [expr.eq]/5 in the constant initializer of a const variable ([expr.const.init])
union U { int a; int b; };
const bool b = &U::a == &U::b;
int main() { return b; }
