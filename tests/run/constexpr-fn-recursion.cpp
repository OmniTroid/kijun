// expect: exit 0
// [dcl.constexpr]/2, /4: a recursive constexpr function, called at run time
constexpr int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
int main() { return fact(5) - 120; }
