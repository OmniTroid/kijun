// expect: exit 0
// [intro.object]/13, /15 (S68): [intro.object]/15's make_x: member accesses through a pointer to an aggregate into storage
// operator new returned for one, the second member first; implicit object creation creates the aggregate and its members
struct X { int a, b; };
int main() { X* p = static_cast<X*>(operator new(sizeof(X))); p->b = 2; p->a = 1; int r = p->a * 10 + p->b; operator delete(p); return r - 12; }
