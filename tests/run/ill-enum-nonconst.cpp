// expect: ill-formed
// [dcl.enum]/5: an integral constant expression
int v = 1; enum E { a = v }; int main() { return 0; }
