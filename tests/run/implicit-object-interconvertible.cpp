// expect: exit 0
// [basic.compound]/5, [expr.static.cast]/12 (S68): the aggregate S chosen at the first access through an S*, and an int* converted
// before then, which points to S's first member (pointer-interconvertible with it)
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); s->b = 2; *q = 1; int r = s->a + s->b; operator delete(p); return r - 3; }
