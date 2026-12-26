// expect: ill-formed
// [basic.def.odr]/2: the same in a block
int f() { struct x {}; int x = 0; struct x {}; return x; }
int main() { return 0; }
