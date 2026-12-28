// expect: not in the reference yet
// [basic.start.static]/2, [stmt.dcl]/3: a block variable with static storage duration initialized by a call of a constexpr function
constexpr int f() { return 1; }
int main() { static int x = f(); return x - 1; }
