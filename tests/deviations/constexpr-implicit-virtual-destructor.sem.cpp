// expect: exit 0
// [class.dtor]/9, [dcl.fct.def.default]/5, [basic.def.odr]/8 (S78): the implicitly declared destructor of D overrides
// B's constexpr virtual destructor and is virtual, so it is odr-used (a virtual member function that is not pure) and
// implicitly defined, and constexpr ([class.dtor]/9): the virtual destructor call of the delete-expression in the constant
// evaluation is part of a core constant expression
struct B { int b = 1; constexpr virtual ~B() {} };
struct D : B { int d = 2; };
constexpr int f() { B* p = new D; int r = p->b; delete p; return r; }
static_assert(f() == 1);
int main() { return f() - 1; }
