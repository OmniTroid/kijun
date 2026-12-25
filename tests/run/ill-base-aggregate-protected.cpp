// expect: ill-formed
// [dcl.init.aggr]/1: a protected base class makes it no aggregate
struct B { int b; }; struct D : protected B { int d; }; int main() { D x = {{1}, 2}; return x.d; }
