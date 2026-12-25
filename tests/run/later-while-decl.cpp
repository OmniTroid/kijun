// expect: not in the reference yet
// [stmt.while]/2: a condition of a while statement that declares a variable
int main() { int n = 3, s = 0; while (int k = n--) s += k; return s; }
