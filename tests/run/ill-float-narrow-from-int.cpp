// expect: ill-formed
// [dcl.init.list]/7: the constant does not convert back to its value
int main() { float f{16777217}; return f > 0; }
