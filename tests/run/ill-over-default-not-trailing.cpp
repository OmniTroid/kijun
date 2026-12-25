// expect: ill-formed
// [dcl.fct.default]/4: each parameter after one with a default argument has one
int f(int x = 1, int y);
int main() { return 0; }
