// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2: the condition reads a variable not usable in constant expressions
struct S { int v; };
bool c = true;
constexpr S s = c ? S{1} : S{2};
int main() { return s.v; }
