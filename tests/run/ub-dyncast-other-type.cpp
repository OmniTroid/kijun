// expect: undefined: the operand of a dynamic_cast does not point to an object of its type [expr.dynamic.cast]/7
// [expr.dynamic.cast]/7: the operand, of type A*, points to an object of class X (cast from void*,
// [expr.static.cast]/12, which leaves the pointer pointing to the X)
struct A { virtual ~A() {} };
struct X { virtual ~X() {} };
struct D : A { };
int main() { X x; void* v = &x; A* a = static_cast<A*>(v); D* d = dynamic_cast<D*>(a); return d != nullptr; }
