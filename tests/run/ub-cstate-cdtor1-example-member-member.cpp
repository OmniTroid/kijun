// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, its first example: `p2 = &bobj.y.i` refers to a member's member of `bobj` before its
// non-trivial constructor begins (functions declared before `bobj` and defined after it, the subset
// lacking `extern`). Clang and GCC do not diagnose it at run time.
struct X { int i; };
struct Y : X { Y(); };                  // non-trivial
Y::Y() {}
struct A { int a; };
struct B : public A { int j; Y y; };    // non-trivial
int* getYI();
int* p2 = getYI();                      // undefined behavior: refers to member's member
B bobj;
int* getYI() { return &bobj.y.i; }
int main() { return 0; }
