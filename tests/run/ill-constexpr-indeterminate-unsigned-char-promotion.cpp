// expect: ill-formed
// [expr.const.core]/2: the conversion to int of an indeterminate value of unsigned char type is undefined
constexpr int f() { unsigned char* p = new unsigned char; unsigned char d = *p; int e = d; delete p; return e & 0; }
static_assert(f() == 0);
int main() { return 0; }
