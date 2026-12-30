// expect: exit 0
// [intro.object]/13, [basic.lval]/11 (S71): an unsigned written first (the choice: unsigned[2]), then a member access through an
// S*: the choice revised to an S, whose int member s.a the unsigned glvalue accessed by its value ([basic.fundamental]/3)
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); unsigned* q = static_cast<unsigned*>(p); S* s = static_cast<S*>(p); *q = 7; s->b = 1; int r = s->a; operator delete(p); return r - 7; }
