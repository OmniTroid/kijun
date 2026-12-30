// expect: exit 0
// [expr.const.core]/2, [expr.new]/9 (S64): an array new-expression of char with a bound evaluated within the constant
// evaluation and fewer initializers than elements, the rest copy-initialized from an empty initializer list
constexpr int g(int n) { char* p = new char[n]{'a', 'b'}; int v = p[0] + p[n - 1]; delete[] p; return v; }
static_assert(g(4) == 97);
int main() { return g(3) - 97; }
