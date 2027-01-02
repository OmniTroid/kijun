// expect: exit 3
// [dcl.ref]/2, [dcl.init.ref]/5.3: an rvalue reference variable bound to a temporary of the literal (S90; before, not in
// the reference yet)
int main() { int&& r = 3; return r; }
