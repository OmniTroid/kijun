// expect: ill-formed
// [dcl.init.general]/1: there are no array designators
int main() { int a[3] = {[1] = 2}; return a[1]; }
