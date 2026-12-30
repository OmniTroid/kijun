// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/6 (S63): an indirection through a pointer into deallocated storage
constexpr int f() { int* p = new int(2); delete p; return *p; }
static_assert(f() == 2);
int main() { return 0; }
