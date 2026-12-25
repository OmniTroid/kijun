// expect: ill-formed
// [dcl.init.list]/7: floating-point to integer
int main() { double d = 2.5; int i{d}; return i; }
