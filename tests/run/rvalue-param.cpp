// expect: exit 2
// [dcl.ref]/2, [dcl.init.ref]/5.3: a parameter of rvalue reference type bound to a temporary (S90; before, not in the
// reference yet)
int f(int&& x) { return x; }
int main() { return f(2); }
