// expect: exit 0
// [intro.object]/13, [expr.add]/4 (S71): an int written through an int* (the choice: int[4]), then arithmetic on an S* to the
// start: the choice revised to S[2], the int becoming s[0].a with its value (implicitRevise)
struct S { int a; int b; };
int main() { void* p = operator new(2 * sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); *q = 1; s[1].a = 3; s[0].b = 2; int r = s[0].a + s[1].a + *q + s->b; operator delete(p); return r - 7; }
