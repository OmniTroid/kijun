// expect: not in the reference yet
// [stmt.goto], [stmt.label]: a goto statement and a label
int main() { int x = 0; goto end; x = 1; end: return x; }
