// expect: ill-formed: line 4: a function shall not have a return type of type function ([dcl.fct]/16)
// [dcl.fct]/16 (S93): a function whose return type is a function type through a typedef-name
typedef int F(int);
F g();
int main() { return 0; }
