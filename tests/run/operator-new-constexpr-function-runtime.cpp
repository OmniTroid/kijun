// expect: exit 1
// [dcl.constexpr]/2, [expr.const.core]/2 (S67): a constexpr function may call operator new, which is not constexpr; called at
// run time, it allocates and deallocates
constexpr int f() { void* p = operator new(4); operator delete(p); return 1; }
int main() { return f(); }
