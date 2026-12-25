// expect: not in the reference yet
// [dcl.ambig.res]/1: `int x(int(a))` declares a function with a parameter `a`; parentheses
// around a parameter's declarator are not in the reference yet
int a = 4;
int x(int(a));
int main() { return 0; }
