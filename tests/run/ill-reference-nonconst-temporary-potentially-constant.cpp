// expect: ill-formed
// [expr.const.init]/6, /8: a reference initialized by a constant expression is usable in constant expressions, the
// temporary of S{3} it binds a member of is not (not of a const-qualified type); before S43 it was read (a bug of S41)
struct S { int v; };
const int& r = S{3}.v;
static_assert(r == 3);
int main() { return r; }
