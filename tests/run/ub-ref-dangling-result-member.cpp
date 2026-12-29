// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8, [expr.ref]: a member of the object a dangling reference result designates
struct S { int v; };
S& f() { S s{1}; S& q = s; return q; }
int main() { return f().v; }
