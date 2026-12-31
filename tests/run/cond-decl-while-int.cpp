// expect: exit 6
// [stmt.while]/2: a condition of a while statement that declares a variable, created and destroyed with each iteration (S79;
// before, a stop)
int main() { int n = 3, s = 0; while (int k = n--) s += k; return s; }
