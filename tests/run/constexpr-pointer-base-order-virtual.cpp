// expect: exit 7
// [conv.ptr]/3, [expr.const.core]/2, /9, [basic.start.static]/2: a conversion to a virtual base class of an object
// with static storage duration is a core constant expression: no bullet of /2 names it, and the object is within its
// lifetime throughout the evaluation; its result is the virtual base class subobject of the most derived object,
// which constant evaluation knows (S46, MODEL.md 14 [I]). So are a reference to the virtual base class and the address
// of its member.
struct A { int a; };
struct D : virtual A { int d; };
int f();
int x = f();
D d;
A* p = &d;
const A& r = d;
int* q = &d.a;
int f() { return (p != nullptr) + 2 * (&r == p) + 4 * (q == &p->a); }
int main() { return x; }
