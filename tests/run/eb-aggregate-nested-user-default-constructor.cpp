// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6.2 through a nested aggregate: b.a.s copy-initialized from {} by S's user-provided default constructor
// ([dcl.init.general]/9.1), no zero-initialization; b.a.k and b.m zero-initialized.
struct S { int x; S() {} };
struct A { int k; S s; };
struct B { A a; int m; };
int main() { B b = {{1}}; return b.a.k - 1 + b.m + b.a.s.x; }
