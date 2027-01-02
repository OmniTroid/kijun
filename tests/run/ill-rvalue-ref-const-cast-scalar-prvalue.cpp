// expect: ill-formed
// [expr.const.cast]/4 (S90): const_cast to an rvalue reference of a prvalue that is not of a class or array type
int main() { int&& r = const_cast<int&&>(1); return r; }
