// expect: ill-formed
// [expr.const.core]/2, [class.temporary]/4, [dcl.constexpr]/6: the temporary's destruction invokes a user-provided
// destructor, a non-constexpr function
struct T { int v; ~T() {} };
constexpr int x = T{5}.v;
int main() { return x; }
