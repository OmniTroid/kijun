// expect: ill-formed
// [dcl.init.list]/7: floating-point to a lower rank, not a constant
int main() { double d = 0.5; float f{d}; return f * 4; }
