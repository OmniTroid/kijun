// expect: exit 0
// [expr.new]/24: the new-initializer `()` value-initializes ([dcl.init.general]/16.4): zero-initialization for a scalar and
// for a class without a user-provided default constructor, then the default member initializers
#include <new>
struct S { int a; int b = 0; };
int main() { int i = 5; new (&i) int(); S s{1, 2}; new (&s) S(); return i + s.a + s.b; }
