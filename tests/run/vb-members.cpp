// expect: exit 13
// member access, member function calls, a static member and a pointer to member of a virtual base
// class, through the most derived class ([expr.ref]/9, [expr.mptr.oper]/2)
struct V { int v; int get() const { return v; } static int s; };
int V::s = 4;
struct A : virtual V { };
struct B : virtual V { };
struct D : A, B { int m() { return get() + s + V::v + this->v; } };
int main() { D d; d.v = 2; int V::* pm = &V::v; d.*pm = 3; return d.m(); }
