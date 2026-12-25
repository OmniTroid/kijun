// expect: ill-formed
// [expr.const.init]: the initializer is not a constant expression ([conv.fpint]/1)
int main() { const int n = 1e10; switch (1) { case n: return 1; } return 0; }
