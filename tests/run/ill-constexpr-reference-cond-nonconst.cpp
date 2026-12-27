// expect: ill-formed
// [expr.const.init]/8: of a conditional's two temporaries the evaluated one is bound; not of a const-qualified type,
// it is not usable in constant expressions
constexpr int g = 1;
struct S { int v; };
constexpr const int& r = g ? S{3}.v : S{4}.v;
static_assert(r == 3);
int main() { return r; }
