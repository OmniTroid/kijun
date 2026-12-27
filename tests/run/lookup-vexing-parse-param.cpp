// expect: exit 0
// [dcl.ambig.res]/1: `int x(int(a))` declares a function with a parameter `a` (redundant parentheses around a
// parameter's declarator-id, [dcl.fct]/3), not a variable initialized from the global `a`; before S47 a stop
int a = 4;
int x(int(a));
int main() { return x(3) == 3 ? 0 : 1; }
int x(int b) { return b; }
