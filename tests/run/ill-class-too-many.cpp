// expect: ill-formed
// [dcl.init.aggr]/15: a clause that appertains to no element
struct S { int a, b; }; int main() { S s = {1, 2, 3}; return s.a; }
