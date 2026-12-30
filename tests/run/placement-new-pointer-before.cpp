// expect: exit 12
// [basic.life]/10: a pointer to a member of the original object and a reference to it automatically refer to the new
// object once its lifetime has started
#include <new>
struct S { int m; int n; };
int main() { S s{1, 2}; int* p = &s.m; S& r = s; new (&s) S{5, 6}; return *p + r.n + (p == &s.m); }
