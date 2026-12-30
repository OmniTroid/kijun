// expect: exit 17
// [basic.start.static]/2, [basic.start.dynamic], [expr.const.core]/2 (S63): `int* p = new int(7);` is dynamic initialization
// (the new-expression's storage is not deallocated within the evaluation), so `a = f()`, initialized before it, reads the
// null pointer value of p's zero-initialization
int f();
int a = f();
int* p = new int(7);
int b = *p;
int f() { return p == nullptr ? 1 : 2; }
int main() { return a * 10 + b; }
