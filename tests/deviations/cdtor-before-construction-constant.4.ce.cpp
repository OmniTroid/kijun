// [class.cdtor]/3, [expr.const.core]/2: in X's mem-initializer for W, the conversion of X* to B* goes
// through X's base class C, derived from B, whose construction has not started
struct B { int b; constexpr B() : b(1) {} };
struct C : B { constexpr C() {} };
struct W { const B* p; constexpr W(const B* q) : p(q) {} };
struct X : W, C { constexpr X() : W((const B*)this) {} };
constexpr X x;
int main() { return 0; }
