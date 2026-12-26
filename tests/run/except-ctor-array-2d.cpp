// expect: exit 1
// [except.ctor]/3: the elements of a two-dimensional array, then of an array member of a member, whose
// initialization completed, destroyed in the reverse order when an element's constructor throws.
extern "C" int putchar(int);
int n = 0;
struct T { char c; T() : c('0' + n++) { if (c == '5') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct S { T m[3]; T k; S() {} };
struct D { T x; S s; D() {} };
int main() {
  try { T a[2][2]; putchar('|'); D d; } catch (int e) { putchar('!'); return e; }
  return 0;
}
