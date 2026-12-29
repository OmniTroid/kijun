// expect: ill-formed
// [expr.const.core]/2: "a modification of an object unless it is applied to ... an object whose lifetime began within
// the evaluation of E": a destructor run within the evaluation writes to a variable with static storage duration
int g = 0;
struct W { int v; constexpr ~W() { g = 1; } };
constexpr int f() { W w{2}; return w.v; }
static_assert(f() == 2);
int main() { return 0; }
