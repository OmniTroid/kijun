// expect: not in the reference yet
// [expr.const.init]/6, /7: a const integer variable initialized by a call of a constexpr function, read in a constant expression
constexpr int f() { return 2; }
int main() { const int x = f(); enum { a = x }; return a - 2; }
