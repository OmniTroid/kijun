// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8: a dangling reference result passed on by another function and read
int& f() { int x = 1; int& q = x; return q; }
int& g(int& y) { return y; }
int main() { return g(f()); }
