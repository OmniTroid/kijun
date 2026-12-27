// expect: exit 6
// [class.union.anon]/1: a bit-field and a const member of anonymous unions of a namespace
static union { unsigned a : 3; char c; };
static union { const int k = 6; long l; };
int main() { a = 9; return (int)a + k - 1 + 0 * (int)sizeof c; }
