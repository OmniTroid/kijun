// expect: exit 1
// [expr.cast]/2, [dcl.name]/1, [dcl.ambig.res]/2's example: `(int())+1;  // expression`
int main() { return (int())+1; }
