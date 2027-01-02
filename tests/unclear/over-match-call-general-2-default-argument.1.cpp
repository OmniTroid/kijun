// [over.match.call.general]/2 with [dcl.fct.default]/1, [over.match.viable]/2 (S92): a call whose postfix-expression is the
// address of an overload set (here of one function) with fewer arguments than parameters, the rest with default arguments.
// clang++ -std=c++2c -pedantic-errors over-match-call-general-2-default-argument.1.cpp && ./a.out; echo $?; g++ the same.
// kijun: not in the reference yet (a stop naming the case).
int g(int x = 4) { return x; }
int main() { return (&g)(); }
