// expect: ill-formed
// [dcl.fct]/4, [basic.def.odr]/2: f(const int) and f(int) are one function, defined twice
int f(const int x) { return x; }
int f(int x) { return x; }
int main() { return f(1); }
