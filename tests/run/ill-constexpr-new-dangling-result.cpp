// expect: ill-formed
// [expr.const.init]/2, /3, /4 (S63): the result points to an object with dynamic storage duration, which is not
// constexpr-referenceable
constexpr int* f() { int* p = new int(1); delete p; return p; }
constexpr int* q = f();
int main() { return 0; }
