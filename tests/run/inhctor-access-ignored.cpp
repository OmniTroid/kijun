// expect: exit 0
// [namespace.udecl]/16: the accessibility of the using-declaration is ignored, and a private base class does not
// make the inherited public constructors inaccessible
struct B { int v; B(int x) : v(x) { } B() : v(0) { } };
struct D : B { private: using B::B; };
struct E : private B { using B::B; int get() { return v; } };
int main() { D d(3); E e(4); return d.v == 3 && e.get() == 4 ? 0 : 1; }
