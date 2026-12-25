// expect: ill-formed
// [dcl.init.ref]/5: not reference-compatible
int main() { const int x = 1; int& r = x; return r; }
