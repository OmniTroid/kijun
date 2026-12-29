// expect: exit 12
// [dcl.constexpr]/6, [expr.const.init]: a constexpr local initialized by a constexpr constructor in a function run at run
// time: its values the constant evaluation gives, written without invoking the constructor; its destructor at block exit
struct S { int a, b; constexpr S(int x) : a(x), b(a + 1) {} };
int g() { constexpr S s(5); return s.a + s.b + 1; }
int main() { return g(); }
