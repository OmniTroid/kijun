// expect: exit 4
// [expr.const.init]/1, /2, /3, [class.temporary]/6, [dcl.constexpr]/6: a constexpr reference at block scope bound to the
// temporary its initializer, a call of a constexpr function, materializes; the temporary's lifetime is extended to the
// reference's, so it is constexpr-referenceable from the point after the declaration (S54)
constexpr int f() { return 4; }
int main() { constexpr const int& r = f(); return r; }
