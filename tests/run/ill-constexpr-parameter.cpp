// expect: ill-formed
// [dcl.constexpr]/1's example: `int next(constexpr int x)` (not for parameters)
int next(constexpr int x) { return x + 1; }
int main() { return next(1); }
