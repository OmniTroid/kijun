// expect: undefined
// [intro.object]/10, /13, [expr.add]/4, [basic.compound]/3 (S73; before, a stop): int arithmetic chose an array of int and wrote its
// second element; the member access through S* then needs an S at the start. Under every set of implicitly created objects with
// one, q points to s.a, no array element, so q + 1 points past its end and q[1]'s indirection is undefined; and an array of two
// ints at the start would have the S's address without either being nested within the other
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); q[1] = 1; s->b = 2; operator delete(p); return 0; }
