// expect: ill-formed
// [expr.new]/24, [dcl.init.aggr]/4 (S63): the aggregate's second element narrows
struct A { int a, b; };
int main() { A* p = new A{1, 2.5}; delete p; return 0; }
