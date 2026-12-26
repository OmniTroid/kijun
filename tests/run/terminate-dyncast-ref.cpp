// expect: terminate
// [expr.dynamic.cast]/10, [except.handle]/8: the exception of a failed cast with no handler
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { };
int main() { A a; B& b = dynamic_cast<B&>(a); (void)b; return 0; }
