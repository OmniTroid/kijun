// [class.cdtor]/3, [expr.const.core]/2: in B's destructor the conversion of D* to A* goes through D's base
// class C, derived from A, whose destruction has completed, while D's has not
struct A { int a = 1; constexpr ~A() {} };
struct C : A { constexpr ~C() {} };
struct D;
struct B { D* d = nullptr; constexpr ~B(); };
struct D : B, C { constexpr D() { d = this; } };
constexpr const A* up(D* p) { return p; }
constexpr B::~B() { if (d) up(d); }
constexpr int run() { { D d; } return 1; }
static_assert(run() == 1);
int main() { return 0; }
