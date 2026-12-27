// expect: ill-formed
// [expr.const.init]/6, /7: a const pointer that is not constexpr is not potentially-constant, so not usable in
// constant expressions
int g;
int* const cp = &g;
constexpr int* q = cp;
int main() { return 0; }
