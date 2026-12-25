// expect: ill-formed
// [dcl.init.list]/7: integer to floating-point, not a constant
int main() { int i = 3; double d{i}; return d; }
