// expect: exit 4
// [basic.life]/10: an aggregate with a trivial destructor destroyed and created again, its new value read through its name;
// the new-initializer a braced-init-list, a direct-list-initialization ([expr.new]/24, [dcl.init.list]/3.4)
#include <new>
struct S { int v; };
int main() { S s{3}; s.~S(); new (&s) S{4}; return s.v; }
