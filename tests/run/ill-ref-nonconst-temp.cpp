// expect: ill-formed
// [dcl.init.ref]/5: a reference to non-const cannot bind to a prvalue
int main() { int& r = 5; return r; }
