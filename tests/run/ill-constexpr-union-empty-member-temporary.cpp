// expect: ill-formed
// [expr.const.core]/2: as in ill-constexpr-union-empty-member-read.cpp, of a temporary created within the evaluation
struct E {};
union U { int v; E e; };
static_assert(U{.e = {}}.v == 0);
int main() { return 0; }
