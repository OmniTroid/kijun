// expect: exit 0
// [stmt.while]/2 and its note (S79): the variable the condition declares, a reference whose class temporary it extends
// ([class.temporary]/6), is destroyed with each iteration, also after the condition that yields false, so the constexpr
// destructor runs four times for n = 3, within the constant evaluation too ([expr.const.core]/2)
struct D { int v; int* c; constexpr ~D() { ++*c; } };
constexpr int f(int n) { int c = 0; while (const int& k = D{n--, &c}.v) {} return c; }
static_assert(f(3) == 4);
int main() { return f(3) - 4; }
