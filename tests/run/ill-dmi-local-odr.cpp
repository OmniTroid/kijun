// expect: ill-formed
// [basic.def.odr]/10: a default member initializer of a local class odr-uses a variable of the enclosing function
int main() { int x = 1; struct L { int a = x; }; L l; return l.a; }
