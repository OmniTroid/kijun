// [class.cdtor]/1, /3, [expr.const.core]/2: `q(&b)` converts a pointer to the member b, whose construction
// has not started, to a pointer to its base class A: not a constant expression
struct A { int a; };
struct B : A { constexpr B() : A{1} {} };
struct C { const A* q; B b; constexpr C() : q(&b) {} };
constexpr C c;
int main() { return 0; }
