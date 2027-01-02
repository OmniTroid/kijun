// docs/UNCLEAR.md, "[dcl.fct]/19, [dcl.init.general]/1: which rule makes ill-formed a function declared through a typedef-name
// of function type with an initializer?", probe 1 (S93). Commands: clang++ -std=c++2c -pedantic-errors X.cpp; g++ the same.
// clang version 21.1.8: rejected, "illegal initializer (only variables can be initialized)".
// g++ (GCC) 16.2.0: rejected, "function 'int f(int)' is initialized like a variable".
// kijun (both tools): not in the reference yet ("an initializer in the declaration of a function through a typedef-name ...").
typedef int F(int);
int g(int x) { return x; }
F f = g;
int main() { return 0; }
