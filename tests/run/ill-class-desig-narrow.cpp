// expect: ill-formed
// [dcl.init.aggr]/5: narrowing in a designated initializer
struct A { int x; }; int main() { A a = {.x = 1.5}; return a.x; }
