// expect: undefined: a pointer to or the value of a non-static member of an object whose construction has not started [class.cdtor]/3
// [class.cdtor]/3: during the initialization of D's base class B, `&p.x` forms a pointer to a direct
// non-static member of the member p, which the members' initializations come after
// ([class.base.init]/15): p's construction has not started. P is an aggregate, so /1 does not apply.
// Clang and GCC do not diagnose it at run time.
struct P { int x; };
struct B { int* q; B(int* p) : q(p) {} };
struct D : B { P p; D() : B(&p.x), p{4} {} };
int main() { D d; return *d.q; }
