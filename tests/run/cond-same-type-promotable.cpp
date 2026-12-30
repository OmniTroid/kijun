// expect: exit 61
// [expr.cond]/7.1: after the lvalue-to-rvalue conversions, second and third operands of the same type give a
// prvalue of that type, not of their promoted type (/7.2's usual arithmetic conversions apply only to operands of
// different types). Before S72 both tools promoted them: sizeof gave 4 and f chose f(int).
struct S { unsigned char b : 3; };
int f(int) { return 1; }
int f(unsigned char) { return 2; }
int g(int) { return 10; }
int g(short) { return 20; }
int h(int) { return 100; }
int h(bool) { return 200; }
int main() {
  unsigned char c = 1;
  short s = 2;
  bool b = true;
  S x{5};
  if (sizeof(b ? c : (unsigned char)2) != 1 || sizeof(b ? s : (short)3) != sizeof(short)) return 1;
  if (sizeof(b ? x.b : (unsigned char)1) != 1 || sizeof(!b ? 'a' : (char)1) != 1) return 2;
  if ((b ? x.b : (unsigned char)1) != 5) return 3;
  return f(b ? c : (unsigned char)2) + g(b ? s : (short)3) + h(b ? b : !b) - 200 + (h(b ? c : (short)1) - 100) * 0 + 39;
}
