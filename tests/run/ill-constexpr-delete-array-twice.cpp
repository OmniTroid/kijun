// expect: ill-formed
// [new.delete.array]/9, [expr.const.core]/2 (S64): the storage was deallocated by an intervening array delete expression
constexpr int f() { int* p = new int[2]; delete[] p; delete[] p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
