// expect: undefined
// [expr.delete]/3 (S63): the same with trivial destructors
struct B { int b; };
struct D : B { int x; };
int main() { B* p = new D; delete p; return 0; }
