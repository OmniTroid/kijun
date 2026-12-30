// expect: not in the reference yet
// [intro.object]/13, [basic.compound]/5 (S68): an int written through an int* first (implicit object creation's choice: int[2]),
// then a member access through an S* to the same storage: defined under the choice of an S, whose first member the int* points to
// (pointer-interconvertible); the machine has chosen int[2] and stops
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); *q = 1; s->b = 2; int r = s->a + s->b; operator delete(p); return r - 3; }
