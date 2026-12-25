// expect: not in the reference yet
// [stmt.if]/4: an init-statement of an if statement
int main() { if (int x = 3; x > 2) return x; return 0; }
