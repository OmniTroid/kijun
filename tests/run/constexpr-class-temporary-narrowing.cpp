// expect: exit 3
// [dcl.init.list]/3, /7.4, [expr.const.core]/2: a constant expression whose value fits the target type is not a
// narrowing conversion, also when it reads a class temporary (S48; before S48 called narrowing)
struct S { int v; int w; };
struct C { char c; };
int main() { char c{S{0, 1}.w}; C k{S{2}.v}; return c + k.c; }
