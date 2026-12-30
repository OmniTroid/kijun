// expect: not in the reference yet
// [intro.object]/2: in a constructor's body the object is not within its lifetime yet, so an object created in a member's
// storage is a complete object, not a subobject: this->m does not name it ([basic.life]/9)
#include <new>
struct M { int v; };
struct S { M m; S() : m{1} { new (&m) M{2}; } };
int main() { S s; return s.m.v; }
