// expect: not in the reference yet
// [expr.cast]/4, [expr.const.cast]: a cast in C-style notation that casts away constness is a const_cast,
// outside the subset (before S40 called ill-formed)
const int a = 2;
int main() { const int* p = &a; int* q = (int*)p; return *q - 2; }
