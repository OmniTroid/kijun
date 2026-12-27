// expect: not in the reference yet
// [expr.const.init]/7: a constexpr pointer read in a constant expression, whose value the subset's constant evaluation does not represent (MODEL.md 9.2)
int g;
constexpr int* p = &g;
constexpr int* q = p;
int main() { return q == &g ? 0 : 1; }
