// expect: ill-formed
// [expr.const.cast]/4: an lvalue to an lvalue reference; 1 is a prvalue
int main() { int& r = const_cast<int&>(1); (void)r; }
