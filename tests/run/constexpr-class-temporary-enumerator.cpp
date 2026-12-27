// expect: exit 12
// [dcl.enum]/5, [expr.const.core]/2: an enumerator's value from a member of a class temporary (S48; before S48 called
// ill-formed)
struct S { int v; int w; };
enum E { a = S{5}.v, b = S{0, 7}.w };
enum class F : char { c = S{1}.v };
int main() { return a + b + static_cast<int>(F::c) - 1; }
