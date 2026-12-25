// expect: ill-formed
// [dcl.init.aggr]/4: a clause without a designator appertains to a base class, and there is none
struct A { int x, y; }; int main() { A a = {.x = 1, 2}; return a.y; }
