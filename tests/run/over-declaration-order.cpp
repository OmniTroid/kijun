// expect: exit 12
// [over.call.func]/3, [basic.lookup.general]: a call considers the functions declared before it, so
// g calls f(long), declared before g, and h, after f(int), calls f(int)
int f(long) { return 1; }
int g() { return f(1); }
int f(int) { return 2; }
int h() { return f(1); }
int main() { return g() * 10 + h(); }
