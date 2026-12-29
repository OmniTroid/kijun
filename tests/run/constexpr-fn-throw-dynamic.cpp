// expect: terminate
// [expr.const.core]/2, [basic.start.static]/2, [basic.start.dynamic]/8: a call of a constexpr function that throws is not
// a constant expression, so `y` is dynamically initialized, and its initialization exits via an exception (S52)
constexpr int f(int x) { if (x < 0) throw 1; return x; }
int y = f(-1);
int main() { return y; }
