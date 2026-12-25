// expect: ill-formed
// [dcl.init.list]/7 for an element (MODEL.md section 14)
int main() { int a[2] = {1, 2.5}; return a[0]; }
