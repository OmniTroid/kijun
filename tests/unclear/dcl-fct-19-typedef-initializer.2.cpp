// docs/UNCLEAR.md, "[dcl.fct]/19, [dcl.init.general]/1: ...", probe 2 (S93): the parenthesized form at block scope.
// Commands: clang++ -std=c++2c -pedantic-errors X.cpp; g++ the same.
// clang version 21.1.8: rejected, "illegal initializer (only variables can be initialized)".
// g++ (GCC) 16.2.0: rejected, "function 'int f(int)' is initialized like a variable".
// kijun (both tools): not in the reference yet (the same stop).
typedef int F(int);
int g(int x) { return x; }
int main() { F f(g); return 0; }
