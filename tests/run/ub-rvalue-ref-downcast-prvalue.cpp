// expect: undefined
// [expr.static.cast]/2 (S90): a class prvalue materialized by [basic.lval]/7 cast to an rvalue reference to a derived class it is not a base class subobject of
struct B { int v; }; struct D : B {}; int main() { D&& d = static_cast<D&&>(B{2}); return d.v; }
