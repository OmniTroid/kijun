// expect: ill-formed: line 4: a typedef of function type shall not be used to define a function ([dcl.fct]/19)
// [dcl.fct]/19's example (S93): `F f { }` uses a typedef of function type to define a function
typedef int F(int);
F f { return 1; }
int main() { return 0; }
