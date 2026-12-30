// expect: exit 0
// [intro.object]/13, [basic.compound]/5 (S71): a member access through an S* first (the choice: S[1]), then an access through an
// int* to the same storage: the int is S's first member, pointer-interconvertible with it
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); s->b = 2; *q = 1; int r = s->a + s->b + *q; operator delete(p); return r - 4; }
