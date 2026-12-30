// expect: ill-formed
// [expr.new]/8 (S64): a bound naming a const variable usable in constant expressions is a core constant expression, so its
// invalid value makes the program ill-formed, even in a branch never evaluated
const int n = -3;
int flag = 0;
int main() { if (flag) { int* p = new int[n]; delete[] p; } return 0; }
