// expect: ill-formed
// [expr.const.init]/7: the initializer is not a constant expression, so n is not usable in one
int main() { const int n = 1e308 + 1e308 > 0; switch (1) { case n: return 1; } return 0; }
