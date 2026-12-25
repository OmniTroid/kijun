// expect: ill-formed
// [dcl.init.ref]/3
int main() { int x = 0; int& r; return x; }
