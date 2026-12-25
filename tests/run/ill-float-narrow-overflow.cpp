// expect: ill-formed
// [dcl.init.list]/7: the conversion of a finite constant overflows to an infinity
int main() { float f{1e300}; return f > 0; }
