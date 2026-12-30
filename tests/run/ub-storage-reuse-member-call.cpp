// expect: undefined
// [basic.life]/2, /7 (S69): a member function called through a pointer to an object whose storage a float reused: the object's
// lifetime has ended and the pointer does not refer to the float
#include <new>
struct S { int x; void f() {} };
int main() { S s{1}; S* ps = &s; new (&s) float(1); ps->f(); new (&s) S{2}; return s.x; }
