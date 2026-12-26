// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, /3: `&q->x` forms a pointer to a direct non-static member of the member b, whose
// construction has not started, b being declared after r ([class.base.init]/15). Clang and GCC do not
// diagnose it at run time.
struct B { int x; B() : x(1) {} };
struct C { B* q; int* r; B b; C() : q(&b), r(&q->x) {} };
int main() { C c; return *c.r; }
