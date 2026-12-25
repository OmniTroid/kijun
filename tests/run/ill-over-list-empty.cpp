// expect: ill-formed
// [over.ics.list]/10: {} converts to int and to double by the identity, so the call is ambiguous
int f(int) { return 1; }
int f(double) { return 2; }
int main() { return f({}); }
