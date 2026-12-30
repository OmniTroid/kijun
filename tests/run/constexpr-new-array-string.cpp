// expect: exit 0
// [expr.const.core]/2, [dcl.init.string] (S64): a string-literal initializing an array new-expression's array of a constant
// bound in a constant evaluation, the elements after its terminating '\0' zero
constexpr int g() { char* p = new char[5]{"abc"}; int v = p[0] + p[4]; delete[] p; return v; }
static_assert(g() == 97);
int main() { return g() - 97; }
