// expect: exit 3
// [expr.cast]/4: a const_cast in C-style notation in a constant expression
const int c = 3;
constexpr int* p = (int*)&c;
static_assert(*p == 3);
int main() { return *p; }
