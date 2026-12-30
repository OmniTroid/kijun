// expect: exit 0
// [basic.indet]/2, [class.copy.ctor]/14 (S72): the memberwise copy carries an unsigned char member's indeterminate or erroneous value; a discarded cast is no use
constexpr int f() { unsigned char c; (unsigned char)c; static_cast<unsigned char>(c); return 1; }
static_assert(f() == 1);
int main() { return 0; }
