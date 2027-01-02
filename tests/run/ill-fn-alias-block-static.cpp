// expect: ill-formed: line 4: a function declaration within a block declared 'static' ([dcl.stc]/4)
// [dcl.stc]/4 (S93): a function declared at block scope through a typedef-name of function type with `static`
typedef int F(int);
int main() { static F f; return 0; }
