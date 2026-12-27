// expect: ill-formed
// [expr.const.init]/8, [expr.const.core]/2: the temporary a constexpr aggregate's reference member binds through a
// member access is not of a const-qualified type, so it is not usable in constant expressions
struct S { int v; };
struct T { const int& m; };
constexpr T t{S{3}.v};
static_assert(t.m == 3);
int main() { return 0; }
