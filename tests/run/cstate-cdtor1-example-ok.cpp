// expect: exit 0
// [class.cdtor]/1, the well-defined lines of its first example: a pointer to `bobj` before its
// construction (`pb`), and `p3 = &xobj.i`, all of X's constructors being trivial: `xobj` is within its
// lifetime from the program's start (functions declared before the objects and defined after them,
// the subset lacking `extern`; MODEL.md 9.1)
struct X { int i; };
struct Y : X { Y(); };                  // non-trivial
Y::Y() {}
struct A { int a; };
struct B : public A { int j; Y y; };    // non-trivial
B* getB();
int* getXI();
B* pb = getB();                         // OK
B bobj;                                 // definition of bobj
int* p3 = getXI();                      // OK, all constructors of X are trivial
X xobj;
B* getB() { return &bobj; }
int* getXI() { return &xobj.i; }
int main() { return (pb == &bobj && p3 == &xobj.i && *p3 == 0) ? 0 : 1; }
