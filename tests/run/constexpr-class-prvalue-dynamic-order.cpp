// expect: exit 0
// [basic.start.static]/2: dynamic initialization where the initializer is not a constant expression: a conditional
// whose condition reads a variable not usable in constant expressions ([expr.const.core]/2), and a comma whose
// discarded left operand's temporary has a user-provided destructor, whose invocation at the end of the
// full-expression ([class.temporary]/4) is not constexpr; `f` reads both before their initialization
struct S { int v; };
struct T { int v; ~T() {} };
bool c = true;
int f();
int y = f();
S s = c ? S{1} : S{2};
S t = (T{1}, S{2});
int f() { return s.v + t.v; }
int main() { return y; }
