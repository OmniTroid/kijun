// expect: ill-formed
// [dcl.enum]/5, [expr.const.core]/2: an enumerator value invoking an undefined constexpr function
constexpr int f();
enum E { a = f() };
constexpr int f() { return 1; }
int main() { return 0; }
