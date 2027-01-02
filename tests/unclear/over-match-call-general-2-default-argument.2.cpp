// [over.match.call.general]/2 (S92): the address of an overload set of two functions as the postfix-expression, resolved by the
// arguments. clang++ -std=c++2c -pedantic-errors over-match-call-general-2-default-argument.2.cpp && ./a.out; echo $?; g++ the
// same. kijun: not in the reference yet.
int f(int) { return 1; }
int f(long) { return 2; }
int main() { return (&f)(0L); }
