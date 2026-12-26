// expect: exit 0
// [class.cdtor]/6, [expr.dynamic.cast]: in B's constructor, run as D's inherited constructor, the object's dynamic
// type is B, so a dynamic_cast of this to D* is the null pointer value
struct B;
struct D;
D* down(B* p);
struct B { virtual ~B() { } int seen; B(int) { seen = down(this) != nullptr; } };
struct D : B { using B::B; };
D* down(B* p) { return dynamic_cast<D*>(p); }
int main() { D d(1); return d.seen == 0 && down(&d) == &d ? 0 : 1; }
