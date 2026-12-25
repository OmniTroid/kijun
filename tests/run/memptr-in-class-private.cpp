// expect: exit 5
// [expr.unary.op]/3: `&C::a` of a private member in the member-specification of C; [class.access.base]/5:
// named in a member of C, so accessible
class C { int a; public: C() : a(5) {} static inline int C::* p = &C::a; };
int main() { C c; return c.*C::p; }
