// expect: not in the reference yet
// [expr.const.init]/7: a constexpr reference read in a constant expression
constexpr int c = 2;
constexpr const int& r = c;
constexpr int x = r;
int main() { return x - 2; }
