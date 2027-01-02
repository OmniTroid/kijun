// expect: exit 6
// [dcl.fct]/1, [basic.scope.scope]/4 (S93): a function returning a pointer to function declared, called and defined
// later
int (*h())(int);
int g(int x) { return x + 5; }
int main() { return h()(1); }
int (*h())(int) { return g; }
