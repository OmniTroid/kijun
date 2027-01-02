// expect: ill-formed: line 6
// [basic.scope.scope]/4, [basic.link]/11 (S93): a function declared through a typedef-name of function type and
// redeclared with another return type
typedef int F(int);
F f;
double f(int);
int main() { return 0; }
