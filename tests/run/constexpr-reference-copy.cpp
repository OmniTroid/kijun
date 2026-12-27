// expect: exit 0
// [expr.const.init]/7, /9: a constexpr reference read in a constant expression, the object it refers to usable in constant expressions
constexpr int c = 2;
constexpr const int& r = c;
constexpr int x = r;
int main() { return x - 2; }
