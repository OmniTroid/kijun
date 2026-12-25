// expect: ill-formed
// [dcl.init.list]/7: from a floating-point type to an integer type, even a constant
int main() { int i{2.0}; return i; }
