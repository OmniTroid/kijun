// expect: not in the reference yet
// [intro.object]/13, [expr.add]/4 (S71): int arithmetic chose int[2] and wrote its second element; a member access through an S*
// afterwards would need the choice revised where a pointer other than the start used the array (Alloc.arith)
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); S* s = static_cast<S*>(p); q[1] = 1; s->b = 2; operator delete(p); return 0; }
