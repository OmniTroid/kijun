// expect: ill-formed
// [dcl.init.aggr]/15, /17: a clause for an empty subaggregate is not elided
struct E {}; struct A { E e; int i; }; int main() { A a = {0, 1}; return a.i; }
