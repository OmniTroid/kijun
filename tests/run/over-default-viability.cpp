// expect: exit 2
// [over.match.viable]/2: f(int, int = 0) is viable for one argument; its exact match beats the
// Conversion of f(long), the default argument taking no part in the comparison
// ([over.match.best.general]/1 counts the arguments of the call)
int f(long) { return 1; }
int f(int, int = 0) { return 2; }
int main() { return f(1); }
