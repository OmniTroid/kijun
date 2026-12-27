// expect: ill-formed
// [dcl.fct]/5, [basic.def.odr]/2: `f(int)` and `f(CI)` declare one function, defined twice
typedef const int CI;
int f(int x) { return x; }
int f(CI x) { return x + 1; }
int main() { return f(1); }
