// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8, [conv.lval]/3: the lvalue-to-rvalue conversion of a reference result designating a local of a function
// whose call has ended (the binding is defined, [dcl.ref]/6)
int& f() { int x = 1; int& q = x; return q; }
int main() { int& r = f(); return r; }
