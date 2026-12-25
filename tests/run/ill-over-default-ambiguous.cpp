// expect: ill-formed
// [over.match.viable]/2: f(int, int = 0) is viable for one argument, and as good as f(int)
int f(int) { return 1; }
int f(int, int = 0) { return 2; }
int main() { return f(1); }
