// expect: undefined: use of an object outside its lifetime [basic.life]
// [expr.call]/7, [basic.stc.auto]/1: a parameter of type int is destroyed when its function exits under either choice of
// the policy (MODEL.md 14), so the reference to it the function returns is dangling when it is read
const int& self(int x) { const int& q = x; return q; }
int main() { int v = self(1); return v; }
