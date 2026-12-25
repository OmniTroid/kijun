// expect: ill-formed
// [dcl.init.list]/3 and /7: a narrowing conversion
int main() { int x = 300; char c{x}; return c; }
