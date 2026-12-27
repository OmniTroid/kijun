// expect: ill-formed
// [expr.const.core]/9: a reference that is not usable in constant expressions, compared by its address
int g;
int& h() { return g; }
int& rd = h();
static_assert(&rd == &g);
int main() { return 0; }
