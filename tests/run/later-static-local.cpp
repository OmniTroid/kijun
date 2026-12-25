// expect: not in the reference yet
// [stmt.dcl]/3: a block variable with static storage duration
int f() { static int n = 0; return ++n; }
int main() { f(); return f(); }
