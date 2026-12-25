// expect: exit 3
// [dcl.fct.default]/9: a default argument is evaluated each time the function is called without an
// argument for the parameter
extern "C" int putchar(int);
int n = 0;
int next() { putchar('n'); return ++n; }
int f(int x = next()) { return x; }
int main() { f(); f(7); f(); return f(); }
