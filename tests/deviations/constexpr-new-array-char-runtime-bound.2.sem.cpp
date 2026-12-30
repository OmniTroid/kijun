// expect: exit 0
// [expr.const.core]/2, [expr.new]/9 (S64): the same with a string-literal
constexpr int f(int n) { char* p = new char[n]{"abc"}; int v = p[0] + p[3]; delete[] p; return v; }
static_assert(f(4) == 97);
int main() { return f(5) - 97; }
