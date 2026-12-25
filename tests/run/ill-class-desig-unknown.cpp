// expect: ill-formed
// [dcl.init.aggr]/4: a designator names a member
struct A { int x; }; int main() { A a = {.z = 1}; return 0; }
