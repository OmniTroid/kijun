// expect: ill-formed
// [dcl.init.general]/15 with [expr.call]/6: an argument is copy-initialized
int f(bool b) { return b; }
int main() { return f(nullptr); }
