// expect: not in the reference yet
// [stmt.label]/2: a case label calling a constexpr function
constexpr int f() { return 1; }
int main() { switch (1) { case f(): return 0; } return 1; }
