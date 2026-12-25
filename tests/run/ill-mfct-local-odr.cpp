// expect: ill-formed
// [basic.def.odr]/10: a local variable of the enclosing function is not odr-usable in a member function of a local class
int main() { int a = 1; struct L { int f() { return a; } }; return L{}.f(); }
