// expect: exit 5
// [intro.object]/2: an object of type M created in the storage of the member s.m, which is not potentially-overlapping, of
// an object within its lifetime: a subobject of s, the corresponding direct subobject of s.m, which s.m then names
#include <new>
struct M { int v; M(int x) : v(x) {} };
struct S { M m; int k; };
int main() { S s{M(1), 2}; new (&s.m) M(3); return s.m.v + s.k; }
