// expect: exit 6
// [expr.const.init]/4, [dcl.constexpr]/6 (S63): a constexpr variable whose initializer creates and deletes an object
constexpr int f() { int* p = new int(5); *p += 1; int v = *p; delete p; return v; }
constexpr int x = f();
int main() { return x; }
