// expect: exit 0
// [intro.object]/13, [basic.compound]/5 (S71; before, a stop): an int written through an int* first (the choice: int[2]), then a
// member access through an S* to the same storage: the choice revised to an S, whose first member the int* points to
// (pointer-interconvertible), with the int's value (implicitRevise, MODEL.md 9.4's S71 [I])
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); *q = 1; s->b = 2; int r = s->a + s->b; operator delete(p); return r - 3; }
