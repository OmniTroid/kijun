// expect: undefined: flowing off the end of a function that returns a value [stmt.return]/4
int f(int x) { if (x) return 1; }
int main() { return f(0); }
