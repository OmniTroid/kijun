// expect: exit 1
// [dcl.constexpr]/6, [expr.const.init]/8: a constexpr reference bound by a static_cast to a temporary of type const int,
// part of its constant initialization, whose value is usable in constant expressions
constexpr const int& r = static_cast<const int&>(1);
static_assert(r == 1);
int main() { return r; }
