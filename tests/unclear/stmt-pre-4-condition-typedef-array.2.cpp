// docs/UNCLEAR.md, "[stmt.pre]/4: does 'The declarator shall not specify ... an array' forbid a condition-declaration of an array
// type through a typedef-name?", probe 2 (S93): a function type through a typedef-name.
// Commands: clang++ -std=c++2c -pedantic-errors X.cpp; g++ the same.
// clang version 21.1.8: rejected, "a function type is not allowed here".
// g++ (GCC) 16.2.0: rejected, "function 'int f(int)' is initialized like a variable".
// kijun (both tools): not in the reference yet ("a condition-declaration of a function type through a typedef-name ...").
typedef int F(int);
int g(int x) { return x; }
int main() { if (F f = g) return 1; return 0; }
