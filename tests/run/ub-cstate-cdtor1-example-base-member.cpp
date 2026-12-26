// expect: undefined: a base class of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, its first example, without `extern`, which the subset lacks: the functions are
// declared before `bobj` and defined after it. `pb` is well-defined; `p1 = &bobj.a` refers to a member of
// a base class of `bobj` before its non-trivial constructor (B's members include a Y) begins, at the
// conversion of `bobj` to A. Clang and GCC do not diagnose it at run time.
struct X { int i; };
struct Y : X { Y(); };                  // non-trivial
Y::Y() {}
struct A { int a; };
struct B : public A { int j; Y y; };    // non-trivial
B* getB();
int* getA();
B* pb = getB();                         // OK
int* p1 = getA();                       // undefined behavior: refers to base class member
B bobj;                                 // definition of bobj
B* getB() { return &bobj; }
int* getA() { return &bobj.a; }
int main() { return pb == &bobj ? 0 : 1; }
