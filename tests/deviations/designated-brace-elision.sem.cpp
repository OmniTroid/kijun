// expect: ill-formed
// [dcl.init.aggr]/5: a designated member of class type is copy-initialized from the expression, without brace elision
struct B { int p, q; }; struct A { B b; int y; };
int main() { A a = {.b = 1, .y = 2}; return a.b.p * 100 + a.b.q * 10 + a.y; }
