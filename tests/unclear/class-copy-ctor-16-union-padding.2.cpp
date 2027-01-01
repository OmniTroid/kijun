// [class.copy.ctor]/16, [basic.indet]/1 (S88): the copy of an automatic union without an active member: its bytes are erroneous values,
// and "copies the object representation" copies them (reading (a)), so `v`'s byte is erroneous.
// clang++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?   (and -fsanitize=address,undefined through asan-run)
// Clang 21.1.8: exit 70 at -O0 (the stack's byte 63), 7 at -O2, no sanitizer report. GCC 16.2.0: exit 7 at -O0 and -O2, no report.
// kijun (reading (a)): erroneous (tests/run/eb-union-pad-copy-no-active-member.cpp).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; U v = u; return rd(&v) + 7; }
