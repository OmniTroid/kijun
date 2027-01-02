// expect: exit 23
// [dcl.fct]/19's example (S93): a typedef of function type declares a function, at namespace and block scope, which a
// later definition spelled with its parameters defines
typedef int F(int);
F f;
int main() { F k; return f(2) + k(3); }
int f(int x) { return x * 10; }
int k(int x) { return x; }
