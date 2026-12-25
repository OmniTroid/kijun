// expect: not in the reference yet
// [stmt.pre]/4: a condition that declares a variable
int main() { if (int x = 3) return x; return 0; }
