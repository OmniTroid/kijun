// expect: exit 2
// [expr.unary.op]/3: `&S::b` in the member-specification of S, which asks for no complete class, is a
// pointer to member of type `int S::*` formed from the member's entity, bound at its point of
// declaration ([basic.scope.pdecl]/1); [class.static.data]/4: an inline static data
// member, initialized in the class, used through `x.*S::p` ([expr.mptr.oper]/2) once S is complete
struct S { int a, b; static inline int S::* p = &S::b; };
int main() { S x{1, 2}; return x.*S::p; }
