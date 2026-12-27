// expect: ill-formed
// [dcl.init.list]/3, /7.4: a constant expression whose value does not fit the target type narrows
struct S { int v; int w; };
int main() { char c{S{0, 1000}.w}; return c; }
