// expect: ill-formed
// [expr.const.cast]/3: std::nullptr_t is not a pointer type
int main() { int* p = const_cast<int*>(nullptr); (void)p; }
