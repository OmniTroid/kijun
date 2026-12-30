// expect: undefined
// [basic.indet]/1, /2: default-initialization by a constructor that does not initialize v leaves v indeterminate
#include <new>
struct S { int v; S() {} };
int main() { S s; s.v = 3; new (&s) S; return s.v; }
