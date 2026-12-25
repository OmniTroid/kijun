// expect: ill-formed
// [dcl.init.list]/3
int main() { int x = {{1}}; return x; }
