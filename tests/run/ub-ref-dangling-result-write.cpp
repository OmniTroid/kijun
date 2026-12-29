// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8, [expr.assign]/2: an assignment through a dangling reference result
int& f() { int x = 1; int& q = x; return q; }
int main() { f() = 2; return 0; }
