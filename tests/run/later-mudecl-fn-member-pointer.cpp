// expect: not in the reference yet
// [expr.unary.op]/3: &D::f for B::f named by D's using-declarator is a pointer to member function of B
// (the class of which f is a member), outside the subset
struct B { int f() { return 1; } };
struct D : B { using B::f; };
int main() { return sizeof(&D::f) > 0 ? 0 : 1; }
