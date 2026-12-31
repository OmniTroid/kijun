// expect: not in the reference yet
// [intro.object]/13, /14 (S73): an access through S* chose an array of S; an access through W*, whose first member is an S, has
// a member of K (the array of W, the S at the start its first member), which the machine does not move to: locations within the
// old S may be held by an evaluation in progress
#include <new>
struct S { int a; int b; };
struct W { S s; int c; };
int main() { void* p = operator new(sizeof(W)); S* s = static_cast<S*>(p); s->a = 1; W* w = static_cast<W*>(p); w->c = 2; int r = w->s.a + w->c; operator delete(p); return r - 3; }
