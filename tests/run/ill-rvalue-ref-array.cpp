// expect: ill-formed
// [dcl.ref]/5 (S90): no arrays of references
int main() { int&& a[2]; return 0; }
