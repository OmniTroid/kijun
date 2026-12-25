// expect: ill-formed
// [dcl.init.ref]/4: int* is not reference-compatible with const int* through a non-const reference
int main() { int x = 0; int* p = &x; const int*& r = p; return x; }
