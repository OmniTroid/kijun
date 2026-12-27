// expect: exit 0
// [expr.mptr.oper]/2, [expr.unary.op]/3: the address of the subobject a constant pointer to data member selects in
// an object with static storage duration is an address constant
struct S { int a; int b; } s;
constexpr int S::* pm = &S::b;
constexpr int* p = &(s.*pm);
static_assert(p == &s.b);
int main() { return p != &s.b; }
