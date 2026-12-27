// expect: exit 4
// [expr.cast]/2, [dcl.name]/1, [dcl.ambig.res]/2's example: `(int(unsigned(a)))+1;  // expression`
int main() { signed char a = 3; return (int(unsigned(a)))+1; }
