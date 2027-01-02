// expect: ill-formed
// [dcl.ref]/5 (S90): no references to references, a spelled `&& &` is not collapsed ([dcl.ref]/7 is for typedef-names)
int main() { int i = 0; int&& &r = i; return 0; }
