// expect: ill-formed
// [dcl.init.list]/7: a const double is not usable in constant expressions ([expr.const.init]/6)
int main() { const double d = 0.5; float f{d}; return f * 4; }
