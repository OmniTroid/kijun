// expect: undefined: a base class of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, /3: the conversion of `&b` to A* in C's mem-initializer, before the construction of the
// member b has begun (members are initialized in declaration order, [class.base.init]/15); `&q->a` would
// follow. Not polymorphic, no virtual base class: the construction states say it (MODEL.md 9.1). Clang and
// GCC do not diagnose it at run time.
struct A { int a; };
struct B : A { B() {} };
struct C { A* q; int* r; B b; C() : q(&b), r(&q->a) {} };
int main() { C c; return 0; }
