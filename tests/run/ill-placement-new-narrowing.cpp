// expect: ill-formed
// [expr.new]/24: a braced-init-list new-initializer is a direct-list-initialization, where narrowing is ill-formed
// ([dcl.init.list]/3.4, /10)
#include <new>
struct S { char c; };
int main() { S s{1}; new (&s) S{300}; return 0; }
