// expect: exit 0
// [expr.new]/27, [except.ctor]/3 (S64): the default member initializer of the third element throws: the
// completed elements destroyed in the reverse order of their construction, the storage deallocated
extern "C" int putchar(int);
int g(int x) { if (x == 2) throw x; return x; }
struct S { int v = g(k++); ~S() { putchar('0' + v); } static int k; };
int S::k = 0;
int main() { try { S* p = new S[4]; delete[] p; } catch (int) { putchar('h'); } return 0; }
