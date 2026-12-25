// expect: ill-formed
// [dcl.init.list]/3.1: designated initializers for a scalar
int main() { int x = {.a = 1}; return x; }
