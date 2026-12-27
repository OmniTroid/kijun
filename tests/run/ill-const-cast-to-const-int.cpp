// expect: ill-formed
// [expr.const.cast]/1: nor to const int
int main() { const int a = 1; int x = const_cast<const int>(a); (void)x; }
