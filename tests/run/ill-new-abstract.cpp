// expect: ill-formed
// [expr.new]/1 (S63): the allocated type shall not be an abstract class type
struct A { virtual void f() = 0; };
int main() { A* p = new A; (void)p; return 0; }
