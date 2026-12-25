// expect: not in the reference yet
// [stmt.if]/2: a constexpr if statement
int main() { if constexpr (true) return 1; else return 2; }
