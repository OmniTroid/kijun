// expect: ill-formed
// [over.match.viable]/2: a parameter without a default argument needs an argument
int f(int x, int y = 2) { return x + y; }
int main() { return f(); }
