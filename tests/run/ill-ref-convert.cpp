// expect: ill-formed
// [dcl.init.ref]/5: a converted value is a temporary
int main() { long x = 1; int& r = x; return r; }
