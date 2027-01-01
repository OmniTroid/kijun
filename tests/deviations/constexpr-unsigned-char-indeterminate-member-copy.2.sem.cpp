// expect: exit 0
// [basic.indet]/2, [class.copy.ctor]/15 (S72): the memberwise copy carries an unsigned char member's indeterminate or erroneous value; a discarded cast is no use
struct U { unsigned char c; int i; };
constexpr int f() { U* p = new U; p->i = 1; U b = *p; delete p; return b.i; }
static_assert(f() == 1);
int main() { return 0; }
