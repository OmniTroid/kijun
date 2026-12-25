// expect: exit 1
// [dcl.init.general]/6, /9: value-initialization zero-initializes the object, its virtual base class
// subobjects included, then runs the implicit default constructor
struct V { int v; int w; };
struct A : virtual V { int a; };
struct D : A { int d; };
int main() { D d{}; D e = D(); A a = A(); return d.v + d.w + d.a + d.d + e.v + e.a + a.v + 1; }
