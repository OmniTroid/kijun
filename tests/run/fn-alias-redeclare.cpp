// expect: exit 3
// [dcl.fct]/19, [basic.scope.scope]/4 (S93): declarations through a typedef-name of function type and one spelled with
// its parameters declare one function
typedef int F(int);
F f;
F f;
int f(int);
int f(int x) { return x; }
int main() { return f(3); }
