// expect: ill-formed
// [expr.const.init]/2, /3, /4: a variable with static storage duration is constexpr-representable at the next point of namespace scope, where an automatic variable is not constexpr-referenceable
int main() { int x = 0; static constexpr int* p = &x; return *p; }
