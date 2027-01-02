// expect: not in the reference yet
// [over.match.call.general]/2 (S92): a call whose postfix-expression is the address of an overload set
int f(int) { return 0; }
int f(long) { return 1; }
int main() { return (&f)(0); }
