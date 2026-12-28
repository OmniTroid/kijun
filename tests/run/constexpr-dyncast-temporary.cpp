// expect: exit 0
// [expr.const.core]/2, [expr.dynamic.cast]/9: the dynamic type of a temporary created within the evaluation is known
// (S50)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
static_assert(dynamic_cast<const D*>(static_cast<const B*>(&static_cast<const D&>(D{}))) != nullptr);
static_assert(dynamic_cast<const C&>(static_cast<const B&>(D{})).c == 2);
static_assert(dynamic_cast<const D&>(static_cast<const B&>(D{})).x == 3);
int main() { return 0; }
