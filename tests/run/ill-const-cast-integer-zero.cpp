// expect: ill-formed
// [expr.const.cast]/3: a null pointer constant of type int is not a pointer
int main() { int* p = const_cast<int*>(0); (void)p; }
