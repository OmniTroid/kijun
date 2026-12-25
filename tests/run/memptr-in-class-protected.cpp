// expect: exit 3
// [expr.unary.op]/3: `&D::x` names the protected member `x` of the base class B, so it is a pointer to
// member of B, `int B::*`; [class.protected]/1: formed in a member of D, its nested-name-specifier
// denotes D, through which access is granted, while D is being defined
struct B { protected: int x = 3; };
struct D : B { static inline int B::* p = &D::x; };
int main() { D d; return d.*D::p; }
