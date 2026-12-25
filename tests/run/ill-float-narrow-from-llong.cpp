// expect: ill-formed
// [dcl.init.list]/7: the constant does not convert back to its value
int main() { double d{9007199254740993LL}; return d > 0; }
