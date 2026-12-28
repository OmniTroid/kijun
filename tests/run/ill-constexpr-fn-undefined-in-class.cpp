// expect: ill-formed
// [expr.const.core]/2: a constexpr static member function defined in its class is undefined in a static data member's initializer in the class, its body analyzed at the closing brace (MODEL.md 9.2 [I])
struct S { static constexpr int f() { return 1; } static constexpr int x = f(); };
int main() { return 0; }
