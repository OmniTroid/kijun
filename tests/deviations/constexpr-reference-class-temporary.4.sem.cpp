// expect: exit 0
// [class.temporary]/6, its second note, [expr.const.init]/8: a constexpr reference to an aggregate temporary whose
// reference member binds a temporary: both are extended, of const-qualified types, and usable (S44)
struct T { const int& m; };
constexpr const T& r = T{1};
static_assert(r.m == 1);
int main() { return r.m - 1; }
