// expect: exit 17
// [dcl.fct.default]/4 (example): a later declaration in the same scope adds a default argument;
// a call before it cannot use it, one after can
int f(int a, int b);
int g() { return f(3, 4); }
int f(int a, int b = 7);
int h() { return f(3); }
int f(int a, int b) { return a + b; }
int main() { return g() + h() - 0; }
