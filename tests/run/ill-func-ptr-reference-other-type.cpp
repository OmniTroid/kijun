// expect: ill-formed: line 4: a reference to long(int) binds only a function lvalue of that type ([dcl.init.ref]/5)
// [dcl.init.ref]/5 (S92): a reference to function binds no function of another type
int g(int x) { return x; }
int main() { long (&r)(int) = g; return 0; }
