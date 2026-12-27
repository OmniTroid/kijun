// expect: exit 3
// [dcl.constexpr]/6: a constexpr reference bound to a member of a temporary through a comma's right operand; it is
// not read in a constant expression (the temporary is not of a const-qualified type, [expr.const.init]/8)
struct S { int v; };
constexpr const int& r = (0, S{3}.v);
int main() { return r; }
