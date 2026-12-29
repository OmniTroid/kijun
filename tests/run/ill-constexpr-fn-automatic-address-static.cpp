// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.init]/2, /3, /4: a constexpr block variable with static storage duration whose value,
// from a call, points to an automatic variable of the function: not constexpr-representable at the nearest point of
// namespace scope after its declaration, so not constant-initializable
constexpr const int* id(const int* p) { return p; }
int main() { constexpr int x = 3; static constexpr const int* q = id(&x); return *q; }
