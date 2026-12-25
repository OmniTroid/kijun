// expect: ill-formed
// [dcl.init.list]/7: a negative value to an unsigned type
int main() { int x = -1; unsigned u{x}; return u == 4294967295u; }
