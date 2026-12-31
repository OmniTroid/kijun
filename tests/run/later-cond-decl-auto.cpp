// expect: not in the reference yet
// [stmt.pre]/4, [dcl.spec.auto]: a placeholder type in a condition-declaration (S79: 'auto' stops)
int main() { if (auto x = 3) return x - 3; return 0; }
