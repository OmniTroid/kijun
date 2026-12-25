// expect: ill-formed
// [dcl.init.aggr]/1: a class with a virtual function is not an aggregate, and it has no constructor
// taking an int ([dcl.init.list]/3.7)
struct A { virtual int f() { return 1; } int x; };
int main() { A a = {1}; return a.x; }
