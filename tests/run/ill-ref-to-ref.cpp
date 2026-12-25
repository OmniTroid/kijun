// expect: ill-formed
// [dcl.ref]/5: no pointers to references
int main() { int x = 0; int&* p = 0; return x; }
