// expect: ill-formed
// [over.match.viable]/2: no function has three parameters
int f(int) { return 1; }
int f(int, int) { return 2; }
int main() { return f(1, 2, 3); }
