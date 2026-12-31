// expect: exit 3
// [stmt.if]/3: an init-statement of an if statement, in the if statement's block scope (S79; before, a stop)
int main() { if (int x = 3; x > 2) return x; return 0; }
