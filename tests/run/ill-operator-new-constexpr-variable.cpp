// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2 (S67): a constexpr variable's initializer invoking ::operator new is not a constant
// expression
constexpr int f() { void* p = ::operator new(4); ::operator delete(p); return 1; }
constexpr int x = f();
int main() { return x; }
