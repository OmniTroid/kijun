// expect: not in the reference yet
// [stmt.ranged]: a range-based for statement
int main() { int a[3] = {1, 2, 3}, s = 0; for (int x : a) s += x; return s; }
