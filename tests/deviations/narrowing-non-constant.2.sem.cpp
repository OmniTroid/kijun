// expect: ill-formed
// [dcl.init.list]/7: narrowing in an array element
int main() { long v = 1; int a[2] = {v}; return a[0]; }
