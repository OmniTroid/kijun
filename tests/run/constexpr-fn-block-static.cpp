// expect: exit 16
// [basic.start.static]/2, [stmt.dcl]/3: a block variable with static storage duration initialized by a call of a
// constexpr function is constant-initialized, its initializer evaluated in the machine's constant mode at the point and
// written as its value (S52)
constexpr int sq(int a) { return a * a; }
int h() { static int s = sq(4); return s++; }
int main() { h(); return h() - 1; }
