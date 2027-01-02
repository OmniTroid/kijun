// expect: ill-formed
// [dcl.ref]/5 (S90): no pointers to references
int main() { int&& * p; return 0; }
