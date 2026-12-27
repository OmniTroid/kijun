// expect: exit 6
// [stmt.for]/1: an init-statement with two init-declarators, whose variables are in scope in the whole loop
int main() { int r = 0; for (int i = 0, j = 1; i < 3; i++) r += j + i; return r; }
