// expect: exit 0
// [stmt.pre]/1: an alias-declaration is an init-statement
int main() { for (using T = int; ;) { T x = 0; return x; } }
