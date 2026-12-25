// expect: undefined
// [expr.static.cast]/10: the pointer to A points to the A of D's Y, which is not the base class
// subobject of an X; the cast to X* is undefined
struct A { int a; };
struct X : A { };
struct Y : A { };
struct D : X, Y { };
int main() { D d; Y* py = &d; A* pa = py; X* px = static_cast<X*>(pa); return px != 0; }
