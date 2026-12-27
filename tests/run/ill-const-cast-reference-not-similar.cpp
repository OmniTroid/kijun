// expect: ill-formed
// [expr.const.cast]/4: a pointer to int does not convert to a pointer to long by a const_cast
int main() { int x = 1; long& r = const_cast<long&>(x); (void)r; }
