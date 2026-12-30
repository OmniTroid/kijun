// expect: exit 0
// [basic.indet]/2: a conditional's second or third operand, a comma's right operand, a cast to unsigned char and a
// discarded-value expression carry the erroneous value with no erroneous behavior
using U = unsigned char;
int one = 1;
int main() { bool b = one == 1; unsigned char c, e = 2;
  unsigned char d = b ? c : e; unsigned char f = b ? c : (unsigned char)1; d = !b ? e : c; d = (0, c); f = (1, (U)c);
  unsigned char g = static_cast<unsigned char>(c); unsigned char h = U(c); unsigned char i = U{c};
  (unsigned char)c; b ? c : (unsigned char)1; (void)d; (void)f; (void)g; (void)h; (void)i; return 0; }
