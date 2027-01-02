// expect: exit 9
// [dcl.fct]/1, [basic.scope.param]/1 (S93): the parameters of the inner function declarator of `int (*h(int x))(int)`
// are the function's, in the scope its body enters
int g(int x) { return x + 1; }
int m(int x) { return x * 3; }
int (*h(int x))(int) { return x ? g : m; }
int main() { return h(0)(2) + h(1)(2); }
