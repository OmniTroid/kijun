// expect: exit 65
// [except.handle]/5: `...` matches any exception.
struct S { };
int f(int k) { try { if (k == 0) throw S(); if (k == 1) throw 1.5; throw &k; } catch (...) { return k + 1; } }
int main() { return f(0) + f(1) * 10 + f(2) * 100 % 256; }
