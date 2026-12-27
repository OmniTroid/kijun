// expect: ill-formed
// [expr.const.cast]/1: no other conversion shall be performed explicitly using const_cast: to int
int main() { const int c = 1; int x = const_cast<int>(c); (void)x; }
