// expect: ill-formed: line 4: a function shall not have a return type of type function
// [dcl.fct]/16 (S93): the function type of an alias-declaration returning a function type through a typedef-name
typedef int F(int);
using G = F();
int main() { return 0; }
