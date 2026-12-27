// expect: ill-formed
// [expr.const.init]/8, [expr.const.core]/2: the temporary of S{3} is not of a const-qualified type, so it is not
// usable in constant expressions although the reference is; before S43 its value was read (a bug of S41)
struct S { int v; };
constexpr const int& r = S{3}.v;
static_assert(r == 3);
int main() { return r; }
